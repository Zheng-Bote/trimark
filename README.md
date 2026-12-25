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
  <img src="https://img.shields.io/badge/Qt-6.12%2B-41CD52?logo=qt&logoColor=white" alt="Qt 6.12+">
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

| macOS (view) | macOS (settings) |
| :---: | :---: |
| ![TriMark on macOS](docs/img/macos_0.png) | ![TriMark on macOS](docs/img/macos_settings.png) |

| Document Outline & Preferences Dialog | Swapped Panels & Custom Editor Colours |
| :---: | :---: |
| ![Document outline and Preferences dialog on Windows 11](docs/img/win_03.png) | ![Swapped panels and custom source editor colours on Windows 11](docs/img/win_05.png) |

## Downloads

Pre-built binaries are available on the
[GitHub Releases](https://github.com/Zheng-Bote/trimark/releases) page: for macOS
in [v0.6.0](https://github.com/Zheng-Bote/trimark/releases/tag/v0.6.0), for
Windows and Linux in [v0.5.0](https://github.com/Zheng-Bote/trimark/releases/tag/v0.5.0).

| Platform | Artifact | Notes |
|---|---|---|
| **Windows 11** (`x64`) | `TriMark-0.5.0-windows-x64-setup.exe` | Self-contained Inno Setup installer (`windows-installer` target, ADR 0006); or [build with MSVC](#windows-msvc) |
| **Linux** (`x86_64`) | `TriMark-0.5.0-Linux-x86_64.AppImage` | `chmod +x` and run; native Wayland + X11/XWayland fallback; or [build AppImage](#linux-appimage) |
| **macOS** (`arm64`) | `TriMark-0.6.0-macos-arm64.dmg` | Self-contained, ad-hoc signed DMG (see [Gatekeeper note](#macos-release-dmg)); or [build DMG](#macos-release-dmg) |

Version 0.6.0 adds the Explorer switch and the full-width preview (see the
[changelog](CHANGELOG.md)); on Windows and Linux, build it from source. The
release also contains a software bill of materials for the macOS disk image
(`TriMark-0.6.0-macos-arm64.spdx.json`, SPDX 2.3).

## Features

### Workspace & Layout
- **Flexible three-panel layout:** switch between Explorer, Preview, Source,
  Preview+Source, or all three panels via the View menu, toolbar, or
  `Ctrl+1`–`Ctrl+5`; add or hide the Explorer next to Preview only and Source
  only (`Ctrl+9`, remembered per view; in Preview+Source it switches to Three
  Panel and back), swap Preview and Source (`Ctrl+6`), reorder panels in
  Preferences, or reset the layout.
- **Session persistence:** window geometry, maximised state, panel layout
  (including the per-view Explorer choices), last folder, active Explorer tab
  and preferences persist via `QSettings`.
- **Drag & drop:** drop any single local Markdown file onto the window to open
  it (switching the folder root automatically if it lies outside the current
  folder).

### Live GitHub-Flavored Markdown Preview & Security
- **Faithful GFM rendering:** powered by `cmark-gfm` (tables, task lists,
  strikethrough, autolinks, tagfilter) and vendored `github-markdown-css`
  (light & dark) in a centred 860 px column with configurable base font size
  (12–24 px, default 15 px). **Full-Width Preview** (`Ctrl+0`) removes the
  860 px limit so the text uses the whole panel width; the choice persists and
  keeps the relative scroll position, and the switch is disabled in views
  without a preview.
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
- **Linux (Dolphin and other file managers):** `packaging/linux/trimark.desktop`
  declares `MimeType=text/markdown;text/x-markdown;` and `Exec=TriMark %F`. For
  an AppImage, the desktop entry must be installed first (for example by an
  AppImage integration tool or by placing `trimark.desktop` in
  `~/.local/share/applications/`).
- **Windows:** the Inno Setup installer registers TriMark under **Open with**
  for `.md`, `.markdown` and `.mdown` (ProgID `TriMark.Markdown`,
  `OpenWithProgids`, `Applications\TriMark.exe\SupportedTypes`) under `HKCU`
  (per-user install) or `HKLM` (all-users install), never as the default
  application, and removes every entry on uninstall. When running without the
  installer, use right-click → **Open with** → **Choose another app** →
  `TriMark.exe`.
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
| Preview+Source / All three panels | `Ctrl+4` / `Ctrl+5` |
| Swap Preview and Source | `Ctrl+6` |
| Side panel: Files / Contents tab | `Ctrl+7` / `Ctrl+8` |
| Show/hide Explorer in Preview only and Source only | `Ctrl+9` |
| Full-Width Preview | `Ctrl+0` |

## Requirements

- **CMake** 3.28 or newer (4.2 or later for the Visual Studio 2026 generator on
  Windows)
- **C++23 compiler:** Apple Clang, Clang, GCC, or MSVC (MinGW is excluded
  because Qt WebEngine requires MSVC on Windows)
- **Qt 6.12 or newer** (developed and released with Qt 6.12.1, ADR 0008), installed via the Qt online
  installer or system packages, including **Widgets**, **WebEngineWidgets**,
  **WebChannel**, **Positioning** (WebEngine dependency), **Svg**,
  **Concurrent**, **Network**, **LinguistTools**, and **Test** (Qt is never
  fetched through Conan)
- **Git**, to fetch `cmark-gfm` (`0.29.0.gfm.13`, BSD-2-Clause, linked
  statically) via CMake `FetchContent`
- **Inno Setup 6.3 or later** (Windows installer only)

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
`packaging/macos/package-macos-dmg.sh` (ADR 0004, moved in ADR 0006; works from
any working directory):

```sh
packaging/macos/package-macos-dmg.sh            # ad-hoc signed, output in dist/
packaging/macos/package-macos-dmg.sh --dry-run  # print every step, change nothing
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

The script also writes `TriMark-<version>-macos-<arch>.spdx.json`, a software
bill of materials in the SPDX 2.3 format. `packaging/sbom/generate_sbom.py`
(Python 3.9 or newer, part of the Xcode Command Line Tools) lists the bundled Qt
libraries, their third-party code and the Chromium components from the SPDX
documents in `<prefix>/sbom` of the Qt installation, and the other components
from `THIRD_PARTY_NOTICES.md`. It fails when a bundled binary has no entry.
`--no-sbom` skips it for a Qt installation without these documents.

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

Build a portable `TriMark-<version>-x86_64.AppImage` with
`packaging/linux/build_appimage.sh` (bundles `packaging/linux/trimark.desktop`,
the Wayland platform + `wayland-egl` plugins and an AppRun hook for X11/XWayland
using `linuxdeploy` and `linuxdeploy-plugin-qt`; works from any working
directory):

```bash
QT_ROOT="$HOME/Qt/6.12.1/gcc_64" packaging/linux/build_appimage.sh
```

`QT_ROOT` defaults to `$HOME/Qt/6.12.0/gcc_64` when unset.

### Windows (MSVC)

Follow these steps to build TriMark and its Windows installer from a clean
Windows 11 x64 machine:

1. **Prerequisites:**
   - **Windows 11** (`x64`)
   - **Visual Studio 2026** (or Visual Studio 2026 Build Tools) with the
     workload **Desktop development with C++** (MSVC v145 toolset, Windows SDK)
   - **CMake 4.2 or later** for the Visual Studio 2026 generator (the copy
     bundled with Visual Studio 2026 qualifies)
   - **Git**
   - **Qt 6.12.1 MSVC kit (`msvc2022_64`)** from the Qt online installer,
     including **Widgets**, **WebEngineWidgets** (Qt WebEngine),
     **WebChannel**, **Positioning** (WebEngine dependency), **Svg**,
     **Concurrent**, **Network**, and **LinguistTools** (plus **Test** if
     building the optional tests)
   - **[Inno Setup 6.3 or later](https://jrsoftware.org/isinfo.php)** (only
     required to build the installer; needed for `x64compatible`)

2. **Open a developer shell:** start **Developer PowerShell for VS 2026** (or
   an **x64 Native Tools** command prompt).

3. **Clone the repository:**

   ```powershell
   git clone https://github.com/Zheng-Bote/trimark.git; cd trimark
   ```

4. **Configure CMake:** the Visual Studio generator is multi-config, so select
   the build type later with `--config` (`CMAKE_BUILD_TYPE` has no effect):

   ```powershell
   cmake -S . -B build-release -G "Visual Studio 18 2026" -A x64 `
     -DCMAKE_PREFIX_PATH="C:/Qt/6.12.1/msvc2022_64" `
     -DBUILD_TESTING=OFF
   ```

   `ISCC.exe` is auto-detected in standard folders; if Inno Setup is installed
   elsewhere, also pass:

   ```powershell
   -DTRIMARK_ISCC="C:/Program Files (x86)/Inno Setup 6/ISCC.exe"
   ```

   CMake generates `build-release\packaging\trimark.iss` from
   `packaging/windows/trimark.iss.in` with the project version from
   `CMakeLists.txt`.

5. **Build TriMark:**

   ```powershell
   cmake --build build-release --config Release --parallel
   ```

   This produces `build-release\src\Release\TriMark.exe`.

6. **Run without the installer (optional):** to run `TriMark.exe` directly
   outside the build environment, deploy the Qt runtime next to it with
   `windeployqt`:

   ```powershell
   C:\Qt\6.12.1\msvc2022_64\bin\windeployqt.exe --release build-release\src\Release\TriMark.exe
   ```

   Then launch `build-release\src\Release\TriMark.exe`.

7. **Build the installer:** run the `windows-installer` target (ADR 0006):

   ```powershell
   cmake --build build-release --config Release --target windows-installer
   ```

   This writes `build-release\dist\TriMark-<version>-windows-x64-setup.exe`.

   The target runs `packaging/windows/BuildInstaller.cmake`, which builds from
   the `Release` configuration only and stops with a message for any other
   configuration, a missing `windeployqt` (set `CMAKE_PREFIX_PATH` or pass
   `-DTRIMARK_WINDEPLOYQT=<path>`), or a missing `ISCC.exe` (pass
   `-DTRIMARK_ISCC=<path>`; the message names the generated `.iss`). It stages
   `TriMark.exe` to `build-release\installer-stage\bin\TriMark.exe` (the
   install rule puts the executable into `bin`), deploys the Qt runtime
   (including Qt WebEngine and, by windeployqt's default, the Qt translations)
   with `windeployqt --release`, and compiles
   `build-release\dist\TriMark-<version>-windows-x64-setup.exe`.

   The installer uses the display name "TriMark Markdown Viewer and Editor",
   keeps the existing `AppId` so newer installers update earlier installations
   in place, installs per user by default (all-users install selectable), offers
   English and German, creates a Start-menu entry and an optional desktop icon,
   and installs `LICENSE` and `THIRD_PARTY_NOTICES.md`. It registers **Open
   with** for `.md`, `.markdown` and `.mdown` (ProgID `TriMark.Markdown`,
   `OpenWithProgids`, `Applications\TriMark.exe\SupportedTypes`) under `HKCU`
   (per user) or `HKLM` (all users), never as the default application, and
   removes every entry on uninstall.

8. **Install and check:** run
   `build-release\dist\TriMark-<version>-windows-x64-setup.exe` (installs per
   user by default; choosing "for all users" asks for administrator rights).
   After setup finishes, right-click a `.md` file in Explorer → **Open with** →
   **TriMark**. Uninstalling via **Settings → Apps** removes the Open-with
   entries.

9. **Optional tests:** configure a second build folder with `-DBUILD_TESTING=ON`,
   build it, and run CTest:

   ```powershell
   cmake -S . -B build -G "Visual Studio 18 2026" -A x64 `
     -DCMAKE_PREFIX_PATH="C:/Qt/6.12.1/msvc2022_64" `
     -DBUILD_TESTING=ON
   cmake --build build --config Release --parallel
   ctest --test-dir build --build-config Release
   ```

   Note: the shell tests under `tests/tools/` need `bash` and are skipped on
   Windows.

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

Every pull request is built and tested by GitHub Actions
(`.github/workflows/build.yml`) on Linux (GCC), macOS (Apple Clang) and Windows
(MSVC 2022) with compiler warnings treated as errors (ADR 0008). The workflow
uses Qt 6.12.1 from Qt's public online repository.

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
packaging/linux/   Linux x86_64 AppImage build script (build_appimage.sh) and desktop entry (trimark.desktop)
packaging/macos/   macOS release DMG packager (package-macos-dmg.sh)
packaging/sbom/    generator of the software bill of materials (generate_sbom.py)
packaging/windows/ Windows Inno Setup 6.3+ installer template (trimark.iss.in), BuildInstaller.cmake and CMake target (windows-installer)
tools/             developer tools (application icon renderer render-app-icon.sh)
tests/             Qt Test suites (one executable per tst_*.cpp)
docs/              arc42, D2/Structurizr diagrams, ADRs, screenshots, PRDs, Tech Specs and plans
```

## Licence

Licensed under **Apache-2.0** (see [`LICENSE`](LICENSE)). Third-party notices
are in [`resources/licenses/THIRD_PARTY_NOTICES.md`](resources/licenses/THIRD_PARTY_NOTICES.md):
`github-markdown-css` 5.9.0 (MIT), `cmark-gfm` (BSD-2-Clause) and Qt (LGPLv3,
dynamically linked).

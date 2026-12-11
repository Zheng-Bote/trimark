# TriMark

<!-- START doctoc -->
<!-- END doctoc -->

TriMark is a cross-platform desktop Markdown reader and editor built with
C++23 and Qt 6. It opens a folder, shows its Markdown files in an explorer,
renders the selected file as GitHub-Flavored Markdown (GFM) and lets you edit
the source with a live, debounced preview.

Version 0.2.0 is released. Building on the 0.1.0 MVP (`mvp-reader-1-core`,
`mvp-reader-2-preview`, `mvp-reader-3-layout` and `mvp-reader-4-persistence`),
it adds two sdd features: `preview-polish` (YAML front matter block, preview
typography and preferences, theme-matched page backgrounds) and
`document-outline` ("Files" and "Contents" tabs with a live heading tree and
GitHub-style heading anchors). The shared MVP design lives in
[`docs/notes/mvp-reader-architecture.md`](docs/notes/mvp-reader-architecture.md).
Architecture: [`docs/arc42.md`](docs/arc42.md) (arc42, with diagrams in
[`docs/architecture/`](docs/architecture/README.md)).

Open a folder, select a Markdown file, edit it and
see the GitHub-style preview update after a short pause while keeping its scroll
position. Edits are saved automatically after an inactivity delay and explicitly
through File → Save and Save As (Ctrl+S, Ctrl+Shift+S), atomically through
`QSaveFile` and off the GUI thread. The window title marks unsaved changes. A
file changed or deleted by another program is never overwritten silently: the
watcher reloads it when there are no local changes, otherwise one conflict dialog
offers "Reload from disk" or "Keep my version", and a deleted file keeps the
editor content until Save or Save As writes it again. Switching files and
quitting save first; a failed save holds the action and offers Save As, Discard
changes or Cancel. One local Markdown file can be dropped anywhere on the window.
The preview uses its own off-the-record Qt WebEngine profile, a Content Security
Policy, a restricted `trimark:` URL scheme, permitted local images only, and safe
link handling.

Panels switch between Explorer, Preview and Source only, Preview + Source and
all three via the View menu, the toolbar and Ctrl+1 to Ctrl+5; Swap (Ctrl+6)
exchanges Preview and Source, Reset Layout restores the default, and the
Preferences dialog sets the panel order, the theme, the auto-save delay, the
preview debounce, the preview font size, the front matter display and (for the
upcoming release) the source editor font size and custom colours for the preview
and the source editor. The window geometry, maximized state, layout, last
folder, Explorer tab and preferences persist through `QSettings`, and the normal
light/dark theme is overridable. Reload asks before discarding unsaved changes;
Exit and closing the window save first. Toolbar and menu icons are TriMark's own
SVGs under `resources/icons/`, rendered with the current palette by
`IconProvider`. TriMark also has an application icon (`resources/app-icon/`), so
the Dock, the task bar, the window title bar and the app bundle show the dark
rounded square with the three panels and the blue "MD" badge instead of the
platform's placeholder.

The Explorer panel has two tabs: "Files" (the file tree) and "Contents", the
headings of the open document as a tree that follows the text while typing.
Ctrl+7 and Ctrl+8 (View menu) select the tab, and the chosen tab is remembered.
Activating a heading (click or Enter) scrolls the preview so the heading is at
the top and the source editor to the heading's line, while the keyboard focus
stays in the outline. Every heading in the preview carries a stable GitHub-style
anchor (`user-content-<slug>`), so in-page links such as `[text](#setup)` work;
a link to a missing anchor does nothing. The headings are collected in the same
cmark-gfm pass that renders the preview, so typing does not parse twice, and
the tree is only rebuilt when the headings actually changed.

The preview sets the text in a centred column of at most 860 px with page
margins and a 15 px base size, so headings, code and tables keep their GitHub
proportions; per-theme page stylesheets and a theme-matched WebEngine background
colour keep the whole preview and its scrollbars dark in dark mode (and light in
light mode) without a white frame or flash. A document that starts with `---`
and later has a `---` or `...` line carries YAML front matter: the preview shows
it as a small, collapsed "Front matter" block with a key/value table (simple
`key: value` lines) and the remaining lines verbatim in a monospace block, or
hides it entirely. The block is built from escaped text only, so front matter
can never inject markup, and the source panel and the file are never changed.
The Preferences dialog's "Preview" group sets the base font size (12–24 px,
default 15) and the front matter display (Collapsed or Hidden); both apply to
the open preview at once without re-rendering, and font size changes keep the
scroll position.

For the upcoming release (`custom-colours`), the Preferences dialog adds a
"Colours" group with separate "Preview" and "Source editor" sub-groups. Each
provides a background colour picker, a text colour picker (showing a colour
swatch and `#rrggbb`, or "Default" when unset) and a "Reset" button that returns
only that panel to its default colours (the current GitHub theme in the preview,
the inherited application palette in the source editor). Setting only one colour of a
panel uses that panel's current default for the other. From the two colours,
TriMark derives readable secondary colours per panel: links (also underlined),
inline code and code blocks, table, heading and rule borders, alternating table
rows, block quotes and muted front matter text in the preview (while painting
the full page background and matching scrollbar colour scheme without flashing),
and selection background and text in the source editor (where the cursor also
follows the text colour). If the effective text and background pair has a
contrast ratio below 4.5:1, the dialog shows a contrast hint in that group while
still applying the colours. Changes take effect immediately without re-rendering
the document, keep the preview's scroll position and persist through `QSettings`
(invalid stored values are ignored and fall back to defaults).

Also for the upcoming release (`appearance`), the theme preference (System,
Light, Dark) applies to the whole TriMark window — Explorer, Contents, source
editor, menus, toolbar, dialogs and preview — without restarting. "Light" and
"Dark" force that colour scheme regardless of the operating system setting (with
a complete fallback application palette on platforms that ignore
`QStyleHints::setColorScheme`); "System" follows the operating system again,
including later system switches, and removes any fallback palette TriMark
installed. Custom colours still override the theme per panel, and a partially
set choice takes its missing colour from the chosen theme. In addition, the
Preferences dialog adds a "Source editor" group with a "Font size:" setting
(8–32 pt, default: the platform's fixed-width font size) that applies
immediately to the source editor, keeps the cursor and vertical scroll position,
leaves the preview unchanged and persists through `QSettings` (an unset or
invalid stored value falls back to the platform default).

Also for the upcoming release (`file-creation`), File → "New Markdown File…"
(Ctrl+N, Cmd+N on macOS; available while a folder is open) creates an empty
Markdown file in the folder selected in the Explorer — or in the folder of the
selected file, or in the opened root folder when nothing is selected. The same
command is the first button in the toolbar and the "New Markdown File…" entry of
the Explorer's context menu: a right click creates the file in the clicked
folder, the folder of a clicked file, or the opened root when the click hits no
entry. On macOS the File menu is in the menu bar at the top of the screen, not in
the TriMark window. A dialog asks for the name and appends `.md` unless it
already ends in `.md` or `.markdown`. Names that are empty, contain
`/ \ : * ? " < > |` or control characters, are `.` or `..`, have an empty stem
(`.md`) or are reserved device names on Windows (`CON`, `NUL`, `COM1` …) are
refused with a message, and the dialog asks again; an existing file is never
overwritten. The new file is then selected in the Explorer and opened like a
click on it, so unsaved changes of the previous file are saved first as on every
file switch. The status bar shows the running version ("TriMark <version>")
permanently on the right; temporary messages appear on the left.

Also for the upcoming release (`file-deletion`), a right click on a file in the
Explorer offers "Move to Trash" (a folder row and empty space keep the
folder-only menu). TriMark asks first, names the file and warns when it is the
open document with unsaved changes; Cancel is the default. Confirming moves the
file to the system trash, so it can be restored there — it is never deleted
permanently, and a platform without a trash or a failed move reports the
system's message and changes nothing. When the trashed file was the open
document, TriMark closes it: Explorer selection, editor, preview and "Contents"
become empty, Save, Save As and Reload are disabled and the title names no file.
A save or load of that document that is still running makes the entry wait
instead of risking its content.

The user interface follows the system locale. German is fully translated
(`i18n/trimark_de.ts`); English is the source language and the fallback for any
unknown locale.

## Requirements

- CMake 3.28 or newer
- A C++23 compiler (Apple Clang, Clang, GCC or MSVC)
- Qt 6.10 or newer (development uses Qt 6.12.1), installed with the Qt online
  installer or provided by the system, including the Qt WebEngine, Qt WebChannel
  and Qt Svg modules. Qt is never fetched through Conan.
- Git, because `cmark-gfm` is fetched with CMake `FetchContent`

`cmark-gfm` (BSD-2-Clause) is not available in ConanCenter and is therefore
pulled by CMake `FetchContent` at the pinned tag `0.29.0.gfm.13` and linked
statically.

## Build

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

### Linux

```bash
cmake -S . -B build -DCMAKE_PREFIX_PATH="$HOME/Qt/<version>/gcc_64" -DCMAKE_BUILD_TYPE=Release
cmake --build build -j ./build/src/TriMark
```

### Windows (MSVC)

Use the MSVC Qt kit (for example `C:/Qt/6.12.1/msvc2022_64`) as
`CMAKE_PREFIX_PATH`. The Visual Studio generator is multi-config, so the build
type is chosen with `--config` at build time; `CMAKE_BUILD_TYPE` has no effect.
A Release build without tests (PowerShell):

```powershell
cmake -S . -B build-release -G "Visual Studio 18 2026" -A x64 `
  -DCMAKE_PREFIX_PATH="C:/Qt/6.12.1/msvc2022_64" `
  -DBUILD_TESTING=OFF
cmake --build build-release --config Release --parallel
```

The executable is `build-release\src\Release\TriMark.exe`. To run it outside
the build environment, copy the Qt runtime (including Qt WebEngine) next to it:

```powershell
C:\Qt\6.12.1\msvc2022_64\bin\windeployqt.exe --release build-release\src\Release\TriMark.exe
```

`BUILD_TESTING` and `CMAKE_PREFIX_PATH` are cached; to change them in an
existing build folder, delete the folder or pass the new values again.

Add `-DTRIMARK_WARNINGS_AS_ERRORS=ON` to treat compiler warnings as errors, as
CI does.

The application icon files under `resources/app-icon/` are committed, so a build
needs no icon tool. Only after changing the master `trimark.svg` regenerate them
with `tools/render-app-icon.sh`, which needs `rsvg-convert` and ImageMagick
(`magick`), plus macOS's `iconutil` for the `.icns`.

## Tests

The test suites use Qt Test and are registered with CTest. All suites need no
display: the CTest registration sets `QT_QPA_PLATFORM=offscreen`, and the
WebEngine suites also set headless Chromium flags:

```sh
ctest --test-dir build --output-on-failure
```

## Platform notes for file watching

External changes are detected with `QFileSystemWatcher` and resolved through
`DocumentManager`. Every save first re-hashes the file on disk, so the hash check
protects the file even where no watcher notification arrives.

- **macOS:** the watcher uses kqueue/FSEvents. `QSaveFile` replaces the inode
  through an atomic rename, so TriMark removes and re-adds the path after every
  save to keep the watch alive.
- **Linux:** inotify follows the inode. The path is re-added after each save and
  after every `fileChanged` notification while the file exists, so editors that
  replace the file atomically are detected. Editors that unlink and recreate the
  file (it briefly does not exist) lose the watch; the pre-save hash check still
  prevents a silent overwrite.
- **Windows:** `ReadDirectoryChangesW` reports attribute and size changes; the
  same remove/add cycle after a save re-arms the watch.
- **Network and virtual file systems** (SMB/NFS, some cloud-sync folders) may
  deliver no or late notifications. The pre-save hash check still prevents a
  silent overwrite; a change notification then arrives on the next access.

## Conan (optional)

No non-Qt Conan dependency exists yet. If one is added later, install it into
the build folder and pass the generated toolchain file to CMake:

```sh
conan install . --output-folder=build --build=missing -s compiler.cppstd=23
cmake -S . -B build -DCMAKE_TOOLCHAIN_FILE=build/conan_toolchain.cmake \
  -DCMAKE_PREFIX_PATH="$HOME/Qt/6.12.1/macos" -DBUILD_TESTING=ON
```

## Project layout

```text
src/core/        documents, rendering, layout, settings, theme, colours, policies, extension interfaces
src/extensions/  built-in extensions: GitHub Markdown CSS assets, front matter block
src/widgets/     Explorer (Files/Contents), Preview and Source panels
src/ui/          main window, layout, appearance, menus, dialogs and icon provider
src/app/         composition root (Application)
resources/       preview shell, script and stylesheet, vendored and page CSS, own toolbar and application icons, third-party notices
tools/           generator scripts, e.g. the application icon renderer
tests/           Qt Test suites, one executable per tst_*.cpp
docs/            arc42, architecture diagrams, ADRs, archived PRDs, Tech Specs and plans
```

## Licence

Apache-2.0. Third-party notices are in
[`resources/licenses/THIRD_PARTY_NOTICES.md`](resources/licenses/THIRD_PARTY_NOTICES.md):
`github-markdown-css` 5.9.0 (MIT), `cmark-gfm` (BSD-2-Clause) and Qt (LGPLv3,
dynamically linked).

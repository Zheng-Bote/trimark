# TriMark

<!-- START doctoc -->
<!-- END doctoc -->

TriMark is a cross-platform desktop Markdown reader and editor built with
C++23 and Qt 6. It opens a folder, shows its Markdown files in an explorer,
renders the selected file as GitHub-Flavored Markdown (GFM) and lets you edit
the source with a live, debounced preview.

The project is under active development. The current milestone is the MVP,
delivered as four sdd features: `mvp-reader-1-core`, `mvp-reader-2-preview`,
`mvp-reader-3-layout` (this feature) and `mvp-reader-4-persistence`. The shared
design lives in
[`docs/notes/mvp-reader-architecture.md`](docs/notes/mvp-reader-architecture.md).

This state provides the three panels, the live preview, the layout and the
settings: open a folder, select a Markdown file, edit it in the source panel and
see the GitHub-style preview update after a short pause while keeping its scroll
position. The preview uses its own off-the-record Qt WebEngine profile, a
Content Security Policy, a restricted `trimark:` URL scheme, permitted local
images only, and safe link handling.

Panels switch between Explorer, Preview and Source only, Preview + Source and
all three via the View menu, the toolbar and Ctrl+1 to Ctrl+5; Swap (Ctrl+6)
exchanges Preview and Source, Reset Layout restores the default, and the
Preferences dialog sets the panel order, the theme, the auto-save delay and the
preview debounce. The window geometry, maximized state, layout, last folder and
preferences persist through `QSettings`, and the normal light/dark theme is
overridable. Reload, Exit and closing the window ask before unsaved changes are
discarded. Toolbar and menu icons are TriMark's own SVGs under
`resources/icons/`, rendered with the current palette by `IconProvider`.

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

Point CMake at your Qt installation with `CMAKE_PREFIX_PATH`:

```sh
cmake -S . -B build \
  -DCMAKE_PREFIX_PATH="$HOME/Qt/6.12.1/macos" \
  -DCMAKE_BUILD_TYPE=Debug \
  -DBUILD_TESTING=ON
cmake --build build -j
```

Add `-DTRIMARK_WARNINGS_AS_ERRORS=ON` to treat compiler warnings as errors, as
CI does.

On Windows with MSVC, use the corresponding Qt kit (for example
`C:/Qt/6.12.1/msvc2022_64`) as `CMAKE_PREFIX_PATH`.

## Tests

The test suites use Qt Test and are registered with CTest. All suites need no
display: the CTest registration sets `QT_QPA_PLATFORM=offscreen`, and the
WebEngine suites also set headless Chromium flags:

```sh
ctest --test-dir build --output-on-failure
```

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
src/core/        documents, rendering, layout, settings, theme, policies, extension interfaces
src/extensions/  built-in extension: GitHub Markdown light/dark CSS assets
src/widgets/     Explorer, Preview and Source panels
src/ui/          main window, layout, menus, dialogs and icon provider
src/app/         composition root (Application)
resources/       preview shell and script, vendored CSS, own icons, third-party notices
tests/           Qt Test suites, one executable per tst_*.cpp
docs/            constitution, ADRs, PRD, Tech Spec, plan
```

## Licence

Apache-2.0. Third-party notices are in
[`resources/licenses/THIRD_PARTY_NOTICES.md`](resources/licenses/THIRD_PARTY_NOTICES.md):
`github-markdown-css` 5.9.0 (MIT), `cmark-gfm` (BSD-2-Clause) and Qt (LGPLv3,
dynamically linked).

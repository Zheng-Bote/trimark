# TriMark

<!-- START doctoc -->
<!-- END doctoc -->

TriMark is a cross-platform desktop Markdown reader and editor built with
C++23 and Qt 6. It opens a folder, shows its Markdown files in an explorer,
renders the selected file as GitHub-Flavored Markdown (GFM) and lets you edit
the source with a live, debounced preview.

The project is under active development. The current milestone is the MVP,
delivered as four sdd features: `mvp-reader-1-core` (this PR),
`mvp-reader-2-preview`, `mvp-reader-3-layout` and
`mvp-reader-4-persistence`. The shared design lives in
[`docs/notes/mvp-reader-architecture.md`](docs/notes/mvp-reader-architecture.md).
This repository state contains the GUI-free core of `mvp-reader-1-core`:
document decoding and loading, GFM rendering with mandatory URL rewriting, and
the extension interfaces.

## Requirements

- CMake 3.28 or newer
- A C++23 compiler (Apple Clang, Clang, GCC or MSVC)
- Qt 6.10 or newer (development uses Qt 6.12.1), installed with the Qt online
  installer or provided by the system. Qt is never fetched through Conan.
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

The test suites use Qt Test and are registered with CTest. The core tests need
no display, so run them offscreen:

```sh
QT_QPA_PLATFORM=offscreen ctest --test-dir build --output-on-failure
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
src/core/        documents, rendering, policies, extension interfaces
src/extensions/  built-in extensions (theme assets arrive with the preview)
src/widgets/     planned (later issues): Explorer, Preview and Source panels
src/ui/          planned (later issues): main window, layout, menus, toolbar
src/app/         planned (later issues): composition root
tests/           Qt Test suites, one executable per tst_*.cpp
docs/            constitution, ADRs, PRD, Tech Spec, plan
```

## Licence

Apache-2.0. Third-party notices are added to the About dialog with the preview
feature; `cmark-gfm` is BSD-2-Clause and Qt is used under LGPLv3.

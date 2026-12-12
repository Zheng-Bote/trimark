---
feature: app-icon
status: archived
archive-after:
touches:
  - resources/app-icon/**
  - tools/**
  - src/**
  - tests/**
  - README.md
  - CHANGELOG.md
  - docs/arc42.md
  - docs/architecture/**
release: 0.4.0
---

# Tech Spec — Application icon (`app-icon`)

## Kontext

PRD: `docs/prd/app-icon.md`. No runtime dependency is added; the generator tools (`rsvg-convert`, `iconutil` on macOS, ImageMagick `magick`) are needed only to regenerate the committed files, never for a build. No ADR.

## Architektur

**Files (`resources/app-icon/`).**
- `trimark.svg` — the master, copied unchanged from the architect's draft (`/private/tmp/claude-501/s/450772245393/scratchpad/appicon/trimark-app-icon.svg`) plus an XML comment with `SPDX-License-Identifier` and copyright in the form the project uses for other files. Letters are paths, no fonts.
- `trimark.icns` — macOS, built with `iconutil` from an `.iconset` with 16, 32, 128, 256, 512 px and their @2x variants.
- `trimark.ico` — Windows, with 16, 24, 32, 48, 64, 128 and 256 px.
- `trimark-16.png`, `-32`, `-48`, `-64`, `-128`, `-256`, `-512.png` — window icon sizes.
- `trimark.rc` — `IDI_ICON1 ICON "trimark.ico"`.

**Generator.** `tools/render-app-icon.sh` (bash, `set -euo pipefail`, SPDX header): checks for the tools and fails with a clear message if one is missing, renders all PNGs with `rsvg-convert`, builds the `.ico` with `magick` and, on macOS only, the `.icns` with `iconutil` (elsewhere it keeps the committed `.icns` and says so). Running it twice produces the same files apart from tool metadata.

**Build (`src/CMakeLists.txt`).**
- macOS: `set(MACOSX_BUNDLE_ICON_FILE trimark.icns)` via the target property `MACOSX_BUNDLE_ICON_FILE`, the `.icns` added to the executable's sources with `MACOSX_PACKAGE_LOCATION Resources`.
- Windows: `trimark.rc` added to the executable's sources when `WIN32`.
- All platforms: the PNGs added to the existing `trimark_ui_resources` under the prefix `/app-icon/`.

**Runtime.** New `ui::IconProvider::applicationIcon()` (or a free function in `ui`) returns a `QIcon` with every PNG size added via `addFile`; `main.cpp` (or `app::Application`, wherever the application object is configured) calls `QApplication::setWindowIcon(...)` once before the main window is created. The About dialog uses `windowIcon()` if it already shows an icon slot; no new About layout.

## Schnittstellen

- `ui::IconProvider::applicationIcon()` → `QIcon`.
- `tools/render-app-icon.sh`.

## Datenmodell

None.

## Umsetzung der Akzeptanzkriterien

- **AC-1** — `tst_iconprovider`: the resource `:/app-icon/trimark-16.png` … `-512.png` exist and load as images of exactly their size; a test reads `resources/app-icon/trimark.svg` from the source tree (path via a compile definition) and checks the SPDX header and that it contains no `<text` element and no arrow path (the absence of the arrow is otherwise checked in review).
- **AC-2** — a CMake-level check is not available in ctest; a test (macOS only, `QSKIP` elsewhere) reads the built bundle's `Info.plist` via a compile definition with the bundle path, or, if that is impractical, the PR's Verification shows `plutil -p` output and `ls Contents/Resources`. State which in the PR.
- **AC-3** — a test checks that `resources/app-icon/trimark.ico` exists and its ICO directory lists 16, 32, 48 and 256 px (parse the 6-byte header and 16-byte entries; 0 means 256); the `.rc` is only compiled on Windows (CI for Windows is on stand-by, PR #16).
- **AC-4** — `tst_iconprovider`: `applicationIcon().availableSizes()` contains 16, 32, 48, 64, 128, 256 and 512; `tst_mainwindow` or an application test: after the start-up path, `QApplication::windowIcon()` is not null.

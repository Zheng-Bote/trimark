---
status: active
---

# Verfassung — TriMark

TriMark is a cross-platform desktop Markdown reader and editor (Explorer | Preview | Source) built with C++23 and Qt 6. This constitution holds the system-wide, durable rules. Feature content (user stories, task lists, planning) belongs in PRD, Tech Spec and Plan. Every change to a rule references an ADR under `docs/adr`.

## Architektur/Layering

1. The code is split into layers with one-way dependencies: `ui` → `widgets` → `core` and `ui` → `core`; `extensions` depend only on the extension interfaces in `core`. `core` never includes Qt Widgets or Qt WebEngine headers, so it stays testable without a GUI.
2. `core` (`src/core/`) owns document I/O, Markdown rendering, settings and the extension interfaces. `widgets` (`src/widgets/`) owns the three panels (Explorer, Preview, Source). `ui` (`src/ui/`) owns the main window, layout management, menus and toolbars. `app` (`src/app/`) wires the objects together.
3. New features such as syntax highlighting, Mermaid, frontmatter templates or MCP connectivity are added through the extension interfaces (render pipeline stages, preview assets, commands), not by editing `MainWindow` or `MarkdownRenderer` for each feature.
4. Disk I/O on large files, Markdown rendering of large documents and any network access never block the Qt GUI thread; they run via QtConcurrent / QThreadPool or asynchronous Qt APIs.
5. The panel layout (visible panels, order, sizes) is data: it is built from a layout model and persisted via QSettings, never hard-coded by position.

## Security

1. Rendered Markdown is untrusted content. Raw HTML from documents is either escaped or sanitised, and the preview's web page has JavaScript access to the local file system, remote URLs and Qt objects restricted to what an ADR explicitly allows.
2. Links clicked in the preview open external URLs in the system browser (`QDesktopServices`), never inside the application's web view; local Markdown links open in TriMark.
3. No credentials, tokens or API keys in source code or version control. Future network features (e.g. MCP) store secrets only in the platform keychain or a user-chosen configuration outside the repository.
4. Only dependencies with permissive licences (MIT, BSD, Apache-2.0, Zlib, BSL-1.0) are allowed, plus Qt under LGPLv3 with dynamic linking. No GPL or AGPL dependencies.

## Strikte Regeln

1. C++23 on every platform; the code compiles without warnings on GCC, Clang, Apple Clang and MSVC with the project's warning flags. Modern idioms: RAII, smart pointers or Qt parent ownership, const correctness, `enum class`, no owning raw pointers outside Qt parent-child trees.
2. No global mutable state, no singletons (except the `QApplication` instance), no macros beyond the ones Qt requires (`Q_OBJECT`, `Q_PROPERTY`, `Q_SIGNALS` etc.).
3. Every user-visible string uses `tr()`; translations are kept in `i18n/trimark_de.ts` and `i18n/trimark_en.ts`.
4. Every source and header file starts with an SPDX header (`SPDX-License-Identifier: Apache-2.0`) and a Doxygen file comment. All code, comments and Doxygen documentation are in English.
5. Generated files (e.g. `rz_config.hpp` from `configure/rz_config.hpp.in`) are never edited by hand.
6. Dependencies are taken from Conan first; only if a library is not available in ConanCenter is it pulled with CMake FetchContent at a pinned tag or commit. Qt itself comes from the system or the Qt installer. Every new dependency needs an ADR.
7. Every acceptance criterion has at least one Qt Test (`tests/`) that names it; `core` logic is covered by unit tests, user-saving behaviour (auto save, external file changes) by tests before it is merged.
8. Data loss is never acceptable: auto save writes atomically (`QSaveFile`), and a file changed on disk by another program is never overwritten silently.

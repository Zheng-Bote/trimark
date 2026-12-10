---
status: accepted
date: 2026-12-10
supersedes: []
references: [constitution.md, CMakeLists.txt, conanfile.py]
---

# ADR 0002 — Tech stack: Qt 6 Widgets + WebEngine, cmark-gfm, Conan first

## Kontext

TriMark has to render GitHub-Flavored Markdown (GFM) identically on Linux, macOS and Windows, and later run JavaScript-based extensions in the preview (Mermaid, client-side syntax highlighting, math). Dependencies must be permissively licensed. The owner prefers Conan for C++ dependencies. On 2026-12-10, ConanCenter has recipes for `md4c`, `yaml-cpp` and `tree-sitter`, but none for `cmark-gfm` (nor `cmark`).

Reloading the whole page with `QWebEngineView::setHtml()` on every (debounced) edit resets the scroll position, flickers and re-initialises every preview script (later Mermaid, highlight.js). `setHtml()` is also limited to 2 MB; real documentation rarely gets there (rendered HTML is roughly 1–1.5 × the Markdown size), so this limit is a secondary reason only.

## Entscheidung

1. **GUI:** Qt 6.10 or newer (development currently on Qt 6.12.1), Qt Widgets, from the system or the Qt online installer, never via Conan. Modules: `Widgets`, `Gui`, `Concurrent`, `WebEngineWidgets`, `WebChannel`, `LinguistTools`, `Test`.
2. **Preview:** `QWebEngineView`. The rendered page is not passed with `setHtml()`. A page shell (template + CSS + JS assets from Qt resources) is loaded once; later updates replace the document body via `QWebChannel` or `runJavaScript`, so the scroll position is kept, scripts initialise once and the 2 MB limit does not apply. Local resources (images relative to the document) are served through a custom URL scheme handler (`trimark:`) restricted to the opened root folder.
3. **Markdown parser:** `cmark-gfm` (BSD-2-Clause), GitHub's reference implementation of GFM, with the extensions `table`, `strikethrough`, `tasklist`, `autolink` and `tagfilter`. It is not in ConanCenter, so it is pulled by CMake `FetchContent` at the pinned tag `0.29.0.gfm.13` and linked statically. If a ConanCenter recipe appears, a follow-up ADR moves it there.
4. **Dependency manager:** Conan 2 (`conanfile.py`, generators `CMakeDeps` + `CMakeToolchain`) for all other non-Qt libraries. A new dependency needs its own ADR.
5. **Build:** CMake ≥ 3.28, C++23, AUTOMOC/AUTORCC, warnings as errors in CI. Tests with Qt Test via CTest.
6. **Styling:** GitHub-style CSS from `github-markdown-css` (MIT), bundled as a Qt resource for light and dark theme; the theme follows `QStyleHints::colorScheme()`.

## Konsequenzen

Positive:

- GFM output matches GitHub's own rendering.
- The web-based preview is the natural host for later extensions (Mermaid, highlight.js, KaTeX).
- No flicker, no scroll jump and no script re-initialisation on live updates.

Negative:

- Qt WebEngine (Chromium) makes the application large (~150–200 MB) and slower to start; it is unavailable on some platforms (e.g. MinGW on Windows: MSVC is required there).
- Two dependency paths (Conan and FetchContent) must be documented in the build guide.
- Qt is LGPLv3: TriMark links Qt dynamically and ships its licence notices.

Constitution rules: implements Strict rule 6 (Conan first) and Security rule 1 (restricted preview); no rule changes.

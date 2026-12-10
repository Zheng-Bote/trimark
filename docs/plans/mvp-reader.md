---
feature: mvp-reader
status: draft
archive-after:
---

# Plan — MVP Markdown reader and editor (`mvp-reader`)

Reihenfolge der Umsetzung. Jede Task nennt das Akzeptanzkriterium, auf das sie einzahlt.

The feature is delivered in four issues, each one feature branch and one pull request (`feat/mvp-reader-<n>-<topic>`), in this order. Every PR builds with `-DTRIMARK_WARNINGS_AS_ERRORS=ON`, passes `ctest` and `sdd gate pre-merge`, updates README and CHANGELOG for what it adds, and is reviewed by Agy before the human merges. Issue 4 also completes the README build guide (Qt installer, Conan, FetchContent, MSVC on Windows) and the diagrams in `docs/arc42.md`.

## Tasks

### Issue 1 — Core rendering and extension interfaces (`trimark_core`)

- [ ] AC-21 Create `trimark_core` target, extension interfaces, `ExtensionRegistry`, immutable `RenderPipeline` snapshots; tests directory wired into CTest.
- [ ] AC-3 `MarkdownRenderer` (cmark-gfm RAII wrappers, GFM extensions, one-time extension registration).
- [ ] AC-4 Safe mode + `tagfilter`; tests with `<script>`, `<iframe>`, `onerror=`, `javascript:` links.
- [ ] AC-16 `TextCodec` (BOM, line endings, UTF-8 validation).
- [ ] AC-7 `ResourcePolicy` and `LocalImageUrlRewriter` (document directory + sub-directories, ADR 0003).
- [ ] AC-15 `LinkPolicy`.
- [ ] AC-5 AC-6 AC-19 `RenderScheduler` (debounce, worker thread, generation counter, 5 MB test).

### Issue 2 — Panels and preview

- [ ] AC-1 `ExplorerWidget` + `MarkdownFileFilterProxy`.
- [ ] AC-5 `SourceEditorWidget` (user edits only emit `textEdited`).
- [ ] AC-4 AC-7 AC-15 `PreviewWidget`, `PreviewPage`, `PreviewSchemeHandler`, `PreviewBridge`, `shell.html` with CSP, `preview.js` (body replacement, scroll restore), scheme registration in `main.cpp`.
- [ ] AC-11 `ThemeManager`, `GithubThemeAssets` (github-markdown-css light/dark + licence file).
- [ ] AC-2 Minimal `MainWindow` + `Application` wiring: open folder, select file, edit, live preview.

### Issue 3 — Layout, menus, toolbar, settings

- [ ] AC-8 AC-9 `LayoutState`, `LayoutManager`, Swap, Reset Layout.
- [ ] AC-17 Menus, shortcuts, `AboutDialog` (TriMark, Qt, cmark-gfm versions).
- [ ] AC-18 `IconProvider` and own SVG icons.
- [ ] AC-10 `SettingsManager`, `PreferencesDialog` (panel order, theme, auto-save delay, debounce).
- [ ] AC-21 Extension commands as `QAction`s in an "Extensions" menu; test extension.

### Issue 4 — Saving, file watching, drag & drop, i18n

- [ ] AC-12 `DocumentManager::save` (`QSaveFile`), `AutoSaveController`, dirty marker in the title, save on file switch and quit.
- [ ] AC-13 `QFileSystemWatcher`, self-change detection by hash, conflict dialog, deleted-file handling.
- [ ] AC-14 Drag & drop of Markdown files.
- [ ] AC-20 Complete `i18n/trimark_de.ts` and `i18n/trimark_en.ts`; translator installation; `tst_translations`.

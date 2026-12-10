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

- [ ] AC-21 Create `trimark_core` and `trimark_extensions` targets, extension interfaces, `ExtensionRegistry` with `shared_ptr` snapshots, immutable `RenderPipeline`; `qt_add_translations` with `SOURCE_TARGETS`; tests directory wired into CTest.
- [ ] AC-3 `MarkdownRenderer` (cmark-gfm RAII wrappers, GFM extensions, one-time extension registration).
- [ ] AC-4 Safe mode + `tagfilter`; tests with `<script>`, `<iframe>`, `onerror=`, `javascript:` links.
- [ ] AC-16 AC-19 `TextCodec` (BOM, line endings, stateless UTF-8 validation) and asynchronous `DocumentManager` load with `diskHash` (no saving yet).
- [ ] AC-7 `ResourcePolicy` (lexical UNC rejection, canonical containment, MIME allowlist), `PreviewUrl`, `LocalUrlRewriter` on the cmark-gfm AST (document directory + sub-directories, ADR 0003).
- [ ] AC-15 `LinkPolicy` and link rewriting in `LocalUrlRewriter`.
- [ ] AC-5 AC-6 AC-19 `RenderScheduler` (debounce, worker thread, generation counter, 5 MB test).

### Issue 2 — Panels and preview

- [ ] AC-1 `ExplorerWidget` + `MarkdownFileFilterProxy`.
- [ ] AC-5 `SourceEditorWidget` (user edits only emit `textEdited`).
- [ ] AC-4 AC-7 AC-15 `PreviewWidget` (own off-the-record profile, hardened settings), `PreviewPage` (navigation + `createWindow`), `PreviewSchemeHandler` (host syntax, path allowlist), `PreviewBridge`, `shell.html` with CSP, `preview.js` (body replacement, scroll restore), scheme registration in `main.cpp`.
- [ ] AC-11 `ThemeManager`, `GithubThemeAssets` (github-markdown-css light/dark), `resources/licenses/THIRD_PARTY_NOTICES.md`.
- [ ] AC-2 Minimal `MainWindow` + `Application` wiring: open folder, select file, edit, live preview.

### Issue 3 — Layout, menus, toolbar, settings

- [ ] AC-8 AC-9 `LayoutState` (per-panel sizes), `LayoutManager`, Swap, Reset Layout.
- [ ] AC-17 Menus, shortcuts with platform fallbacks, `AboutDialog` (TriMark, Qt, cmark-gfm versions, third-party notices).
- [ ] AC-18 `IconProvider` (`QIconEngine`) and own SVG icons.
- [ ] AC-10 `SettingsManager`, `PreferencesDialog` (panel order, theme, auto-save delay, debounce).
- [ ] AC-21 Extension commands as `QAction`s in an "Extensions" menu; test extension.

### Issue 4 — Saving, file watching, drag & drop, i18n

- [ ] AC-12 `DocumentManager::save`/`saveAs` (async, `QSaveFile`, read-only guard), Save/Save As actions, `AutoSaveController`, dirty marker, save-before-switch and save-before-close with the three-way fallback dialog.
- [ ] AC-13 Pre-save disk-hash check, `QFileSystemWatcher` (re-added after each save), self-change detection by hash, single conflict dialog, deleted-file handling.
- [ ] AC-14 Drag & drop of one Markdown file, forwarded from editor and preview, root switch.
- [ ] AC-20 Complete `i18n/trimark_de.ts` and `i18n/trimark_en.ts`; translator installation; `tst_translations`.

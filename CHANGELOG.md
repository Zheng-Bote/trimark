# Changelog

All notable changes to this project will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [Unreleased]

### Added

- CI build and test matrix (`.github/workflows/build.yml`): every pull request
  and every push to `main` builds TriMark on Linux (GCC), macOS (Apple Clang)
  and Windows (MSVC 2022) with `-DTRIMARK_WARNINGS_AS_ERRORS=ON
  -DBUILD_TESTING=ON` and runs `ctest --output-on-failure`. Qt comes from the Qt
  online repositories (aqtinstall) with WebEngine, WebChannel and Positioning;
  the platform actions are pinned to commit SHAs, the Qt download is cached and
  the test logs of a failed job are uploaded as an artifact.
- README: supported platforms and the build status badge.
- Persistence feature `mvp-reader-4-persistence`: `DocumentManager::save` and
  `saveAs` write atomically through `QSaveFile` on a one-thread pool, re-hash
  the file before writing (`SaveMode` Auto/Explicit/KeepMine), refuse read-only
  documents and only clear dirty when the saved revision is still current.
- `AutoSaveController` with the delay from `editor/autosaveDelayMs` (default
  2 s), pause on conflicts and deleted files, and resume after a successful
  save, Save As, reload or "Keep my version".
- `QFileSystemWatcher` integration with hash-based self-change detection: own
  saves are ignored, external changes reload or open one conflict dialog
  ("Reload from disk" / "Keep my version" / "Cancel", where Cancel is the
  default and the Escape button and leaves a persistent status note), deleted
  files keep the content and pause auto save. A file that exists but cannot be
  read is no longer reported as deleted.
- File → Save and Save As with `QKeySequence::Save`/`SaveAs`, `.md` suffix
  normalisation, root switch and title updates; switching files and quitting
  save first and offer "Save As…" / "Discard changes" / "Cancel" when the save
  fails. Reload keeps its discard question. A suffix appended after the Save As
  dialog confirms "Replace <file>?" (default Cancel) before overwriting.
- Save races are closed: a pending switch or quit saves again when text arrived
  during a running save, a load invalidates stale save outcomes and refuses
  saves while it runs, switches and quits use the auto-save mode (a removed file
  is never recreated), a conflict found only by the pre-save check pauses auto
  save and offers the dialog, and only one modal dialog is open at a time. While
  a load is pending the editor is read-only, switches and quits save nothing of
  the document being replaced, watcher results that arrive during a dialog are
  re-evaluated after it closes, and a failed save never re-opens its dialog from
  a queued second save.
- Drag & drop of exactly one local Markdown file anywhere on the window,
  forwarded by the source editor (which refuses URL insertion) and the preview,
  including the web view's internal focus proxy; a file outside the root makes
  its folder the new root.
- Complete German translation (`i18n/trimark_de.ts`), `Application` installs the
  TriMark and Qt translators for the system locale with English as fallback;
  `i18n/trimark_en.ts` holds plural forms only.
- Qt Test suites for auto save, the save/watch/conflict behaviour of
  `DocumentManager`, the save, drop and quit paths of the main window, and the
  completeness and installation of the translations.
- README platform notes for file watching on macOS, Linux, Windows and network
  file systems.

- Layout feature `mvp-reader-3-layout`: `LayoutState` with `PanelId`,
  `LayoutMode`, per-panel sizes and pure `visiblePanels`, `swapPreviewSource`,
  `withMode`, `defaultLayout` and order validation functions (`trimark_core`).
- `LayoutManager` (`trimark_ui`) that arranges the existing panel widgets with
  `QSplitter::insertWidget` without recreating them, hides panels per mode and
  restores each panel's own size; layout actions form one exclusive
  `QActionGroup`.
- File (Open Folder, Reload, Exit), View (single, two and three panel, Swap,
  Reset Layout), Settings (Preferences) and Help (About) menus plus a toolbar,
  with the shortcuts of the shared architecture and platform fallbacks
  (Refresh plus Ctrl+R, Ctrl+1 to Ctrl+6).
- `SettingsManager` (`trimark_core`) as the only `QSettings` user: typed getters
  and setters, validated reads, injected backend; window geometry, maximized
  state, layout, last folder, theme, auto-save delay and preview debounce.
- `PreferencesDialog` for panel order, theme, auto-save delay (500–60000 ms) and
  preview debounce (300–500 ms) with immediate effect, and `AboutDialog` with
  the TriMark, Qt and cmark-gfm versions and the third-party notices as a Qt
  resource.
- `IconProvider` backed by a `QIconEngine` that renders TriMark's own SVGs from
  `resources/icons/` with `currentColor` substituted from the palette at paint
  time and the requested device pixel ratio.
- Extension commands registered in `ExtensionRegistry` appear as actions in an
  "Extensions" menu.
- Reload, Exit and closing the window ask "Discard unsaved changes…?" with
  Cancel as the default; the confirmation is injectable, so tests never block.
- Qt Test suites for layout state, layout manager, settings manager,
  preferences dialog, icon provider and the extended main window (layout,
  menus, shortcuts, About, extension menu, preferences, confirmation, session
  restore).

- Three-panel MVP main window (`Explorer | Preview | Source`) with an
  "Open Folder" action and the `Application` composition root.
- `ExplorerWidget` and `MarkdownFileFilterProxy`: asynchronous folder opening,
  Markdown-only filter (`.md`, `.markdown`, `.mdown`, case-insensitive) and
  directories before files.
- `SourceEditorWidget` that emits `textEdited` only for user edits.
- Live preview (`PreviewWidget`, `PreviewPage`, `PreviewSchemeHandler`,
  `PreviewBridge`) with its own off-the-record Qt WebEngine profile, a
  one-time shell load, body replacement through QWebChannel, preserved scroll
  position and safe external link handling.
- `trimark:` URL scheme registered before `QApplication`: `trimark://app`
  serves an exact resource allowlist, `trimark://doc/img` re-checks
  `ResourcePolicy` against the current document directory.
- Preview CSP in `shell.html` and hardened `QWebEngineSettings`.
- `ThemeManager` (system/light/dark) and the `GithubThemeAssets` extension that
  provides the vendored github-markdown-css 5.9.0 light and dark sheets.
- `resources/licenses/THIRD_PARTY_NOTICES.md` with the github-markdown-css
  (MIT), cmark-gfm (BSD-2-Clause) and Qt (LGPLv3) notices.
- Qt Test suites for the filter proxy, source editor, scheme handler, preview
  page, preview widget, theme manager and main window wiring; WebEngine suites
  run headless through CTest.
- `trimark_core` static library with the GUI-free core of the
  `mvp-reader-1-core` feature: `Document`, `TextCodec`, `DocumentManager` (load only),
  `MarkdownRenderer`, `LocalUrlRewriter`, `PreviewUrl`, `PathGuard`, `ResourcePolicy`,
  `LinkPolicy`, `RenderPipeline` and `RenderScheduler`.
- `trimark_extensions` static library target for built-in extensions.
- Extension interfaces (`IMarkdownPreprocessor`, `IHtmlPostprocessor`,
  `IPreviewAssetProvider`, `Command`) and `ExtensionRegistry` with immutable
  `shared_ptr` pipeline snapshots.
- GitHub-Flavored Markdown rendering with cmark-gfm: tables, strikethrough,
  task lists, autolinks and tagfilter, with safe mode and the mandatory AST URL
  rewriting pass.
- Asynchronous document loading on a private worker thread with SHA-256 disk
  hashes, UTF-8 BOM and line-ending preservation, and read-only handling for
  invalid UTF-8.
- Debounced off-thread render scheduling with a generation counter that drops
  superseded results.
- Qt Test suites for text codec, document manager, Markdown renderer, URL
  rewriter, resource policy, link policy, render scheduler and extension
  registry; CTest integration with `QT_QPA_PLATFORM=offscreen`.
- Project README with build, test and optional Conan instructions.

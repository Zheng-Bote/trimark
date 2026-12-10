# Changelog

All notable changes to this project will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [Unreleased]

### Added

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

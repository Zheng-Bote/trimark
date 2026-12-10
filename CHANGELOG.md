# Changelog

All notable changes to this project will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [Unreleased]

### Added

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

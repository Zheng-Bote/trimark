---
feature: mvp-reader-1-core
status: archived
archive-after:
touches: ["CMakeLists.txt", "src/CMakeLists.txt", "src/core/**", "src/extensions/**", "tests/**", "README.md", "CHANGELOG.md"]
release: 0.1.0
---

# PRD — MVP 1 — core rendering and extension interfaces (`mvp-reader-1-core`)

## Problem

TriMark needs a GUI-free core that turns Markdown into safe GitHub-Flavored HTML, decides which local resources and links a document may use, loads documents without blocking the GUI thread and offers extension points for later features. Without it, no panel can show anything, and security rules would end up scattered over widgets.

## Ziel

A tested static library `trimark_core` (plus the `trimark_extensions` target) renders GFM with cmark-gfm, rewrites local image and link URLs on the AST under the rules of ADR 0003, decodes text files exactly, loads documents asynchronously and provides the extension interfaces and registry. No widgets yet.

Part of the TriMark MVP (split of the former feature `mvp-reader` on 2026-12-10). Shared design: `docs/notes/mvp-reader-architecture.md`. Source requirements: the owner's original brief (formerly `data/prompt.md`, removed on 2026-12-10, see git history; its content is fully covered by the PRDs, the shared architecture and the ADRs), as amended by ADR 0002, ADR 0003 and the owner's decisions of 2026-12-10.

## Nutzer

- Developers and technical writers who read and maintain Markdown documentation in project folders, on Linux, macOS and Windows.

## Umfang

- Targets `trimark_core` and `trimark_extensions`; translations scan both (`SOURCE_TARGETS`).
- `MarkdownRenderer` with GFM extensions, `LocalUrlRewriter`, `PreviewUrl`, `PathGuard`, `ResourcePolicy`, `LinkPolicy`.
- `TextCodec`, `Document`, `DocumentManager` (asynchronous load only).
- `RenderPipeline`, `RenderScheduler`, extension interfaces and `ExtensionRegistry`.
- README build guide, CHANGELOG.

## Nicht-Ziele

- Widgets, preview web view, scheme handler, main window (`mvp-reader-2-preview`, `mvp-reader-3-layout`).
- Saving, auto save, file watching (`mvp-reader-4-persistence`).

## Akzeptanzkriterien

- **AC-1** The renderer produces GFM HTML for headings, emphasis, strikethrough, fenced and indented code blocks (with `language-<x>` class), tables, task lists, block quotes, links, autolinks, images, horizontal rules and nested lists.
- **AC-2** Raw HTML in a document cannot run code: `<script>`, `<iframe>`, `<style>` and similar tags are filtered, event-handler attributes and `javascript:` URLs never reach the output.
- **AC-3** `RenderScheduler` renders only after a debounce of 300 ms (configurable 300–500 ms), never on every request; rapid requests are coalesced into one render of the newest text.
- **AC-4** Rendering runs off the GUI thread on the scheduler's own pool; only the newest result is delivered, and a queued render that is already superseded does not run.
- **AC-5** Local images are rewritten to `trimark://doc/img?path=…` only if they lie in the document's directory or a sub-directory (relative, absolute or `file:` URL); `..` and symlink escapes, network/UNC, device and drive-relative paths (refused before any file-system access), non-image content (also when disguised by extension), remote URLs and every local image without a document directory are refused.
- **AC-6** Links are classified as external (`http`, `https`, `mailto`), local Markdown inside the opened root (rewritten to `trimark://doc/link?path=…`, fragment kept percent-encoded), in-page (`#anchor`, unchanged) or blocked (URL emptied); paths containing `#` or `%` are handled without double decoding.
- **AC-7** Files are decoded and encoded as UTF-8 with BOM and LF/CRLF preserved; invalid UTF-8 (including a truncated trailing sequence) yields a read-only document; `DocumentManager` records text, format and SHA-256 disk hash, reports missing paths, directories and read errors as `loadFailed`, and marks the document dirty on `setText`.
- **AC-8** A 5 MB document loads and renders on worker threads (thread ≠ GUI thread) in under 5 s; a load result for a path that is no longer current is dropped.
- **AC-9** Extension interfaces for Markdown preprocessors, HTML postprocessors, preview assets and commands exist; `ExtensionRegistry` builds immutable `shared_ptr` pipeline snapshots; a registered test pre-/postprocessor is applied, and a snapshot stays valid after the registry is destroyed.

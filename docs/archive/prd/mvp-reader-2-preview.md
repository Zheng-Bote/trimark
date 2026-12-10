---
feature: mvp-reader-2-preview
status: archived
archive-after:
touches: ["CMakeLists.txt", "src/CMakeLists.txt", "src/main.cpp", "src/app/**", "src/widgets/**", "src/ui/**", "src/core/**", "src/extensions/**", "resources/**", "tests/**", "i18n/**", "cmake/**", "README.md", "CHANGELOG.md"]
release: 0.1.0
---

# PRD — MVP 2 — panels and live preview (`mvp-reader-2-preview`)

## Problem

The core can render Markdown, but the user cannot see or edit anything yet. TriMark needs the three panels — explorer, live preview, source editor — wired into a first main window, with a preview that is fast, keeps its place and cannot be abused by document content.

## Ziel

The user opens a folder, picks a Markdown file in the explorer, edits it in the source panel and sees a GitHub-style preview that updates after a short pause, keeps its scroll position, follows the light/dark theme, shows only permitted local images and handles links safely.

Part of the TriMark MVP (split of the former feature `mvp-reader` on 2026-12-10). Shared design: `docs/notes/mvp-reader-architecture.md`. Source requirements: the owner's original brief (formerly `data/prompt.md`, removed on 2026-12-10, see git history; its content is fully covered by the PRDs, the shared architecture and the ADRs), as amended by ADR 0002, ADR 0003 and the owner's decisions of 2026-12-10.

## Nutzer

- Developers and technical writers who read and maintain Markdown documentation in project folders, on Linux, macOS and Windows.

## Umfang

- `ExplorerWidget` + `MarkdownFileFilterProxy`, `SourceEditorWidget`.
- `PreviewWidget` with own off-the-record profile, `PreviewPage`, `PreviewSchemeHandler`, `PreviewBridge`, `shell.html` (CSP), `preview.js`, scheme registration in `main.cpp`.
- `ThemeManager`, `GithubThemeAssets` (github-markdown-css light/dark), `resources/licenses/THIRD_PARTY_NOTICES.md`.
- Minimal `MainWindow` (three panels side by side, "Open Folder") and `Application` composition root.

## Nicht-Ziele

- Layout modes, panel order, menus beyond "Open Folder", toolbar, settings, Preferences (`mvp-reader-3-layout`).
- Saving, auto save, file watching, drag & drop, translations content (`mvp-reader-4-persistence`).

## Akzeptanzkriterien

- **AC-1** After "Open Folder", the explorer shows the folder's sub-directories and only files with the extensions `.md`, `.markdown`, `.mdown` (case-insensitive), directories first; a folder with 5,000 Markdown files opens without blocking the GUI thread.
- **AC-2** Selecting a Markdown file in the explorer loads it into the source panel and renders it in the preview panel.
- **AC-3** Only user edits in the source panel trigger a debounced re-render; loading a document does not count as an edit; the preview keeps its scroll position across updates.
- **AC-4** The preview page cannot run document code or reach the network: the page shell sets the CSP of the shared architecture, the profile is off-the-record with the hardened settings (no remote access, no `file:` access, no DNS prefetch, no hyperlink auditing, no plugins, no new windows), and `trimark://app` serves only the allowlisted paths.
- **AC-5** `PreviewSchemeHandler` serves `trimark://doc/img?path=…` only after re-checking `ResourcePolicy` against the directory of the currently shown document and refuses every other `trimark://doc` request.
- **AC-6** Clicking an external link opens it in the system browser; clicking a link to a local Markdown file inside the opened folder opens it in TriMark; `#anchor` links scroll inside the preview; the preview never navigates away and never opens a new window (also not via middle-click or `target="_blank"`).
- **AC-7** The theme follows the system colour scheme by default (unknown counts as light) and can be forced to light or dark through `ThemeManager`; a change switches the preview CSS without reloading the document; all CSS assets of registered providers are applied in registration order.

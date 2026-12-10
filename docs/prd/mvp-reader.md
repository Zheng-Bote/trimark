---
feature: mvp-reader
status: draft
archive-after:
touches: ["CMakeLists.txt", "src/**", "tests/**", "resources/**", "i18n/**"]
---

# PRD — MVP Markdown reader and editor (`mvp-reader`)

## Problem

Documentation written in Markdown lives in folders and repositories. Reading and editing it needs either a heavy IDE or a note-taking app with its own vault format. There is no lightweight, cross-platform tool that combines a folder explorer, a faithful GitHub-Flavored Markdown (GFM) preview and a plain source editor, and that can be extended later (syntax highlighting, Mermaid, frontmatter templates, MCP).

## Ziel

TriMark opens a folder, shows its Markdown files in an explorer, renders the selected file as GitHub-style HTML and lets the user edit the source with a live, debounced preview. Panels can be shown, hidden and reordered; the layout, theme and window state survive restarts. Edits are saved automatically without ever losing data. The code base provides extension interfaces, so later features plug in without changing the main window or the renderer.

Source requirements: `data/prompt.md`, as amended by ADR 0002, ADR 0003 and the decisions of 2026-12-10 (own SVG icons, file watcher with conflict handling, preview security, two-panel mode = Preview + Source).

## Nutzer

- Developers and technical writers who read and maintain Markdown documentation in project folders, on Linux, macOS and Windows.

## Umfang

- Explorer panel: folder tree with sub-directories and Markdown files (`.md`, `.markdown`, `.mdown`).
- Preview panel: GFM rendered by cmark-gfm in a `QWebEngineView`, GitHub-style light and dark CSS.
- Source panel: plain-text Markdown editor (`QPlainTextEdit`).
- Layout modes: single panel (Explorer, Preview or Source), two panels (Preview + Source), three panels (default Explorer | Preview | Source); configurable panel order and "Swap" (exchanges Preview and Source).
- Toolbar with bundled SVG icons and menus File / View / Settings / Help with keyboard shortcuts; Preferences dialog (panel order, theme, auto-save delay, preview debounce); About dialog with versions and third-party licence notices.
- Live preview with debounce; rendering off the GUI thread; scroll position kept.
- Auto save (atomic), explicit Save and Save As, file watcher with conflict handling, drag & drop of Markdown files.
- Local images in the document's directory and its sub-directories, referenced by relative or absolute path (ADR 0003).
- Settings persistence via `QSettings`.
- German and English UI, following the system locale.
- Extension interfaces in `core` (Markdown preprocessor, HTML postprocessor, preview assets, command registry), used by the built-in features.

## Nicht-Ziele

- Syntax highlighting, Mermaid, math, frontmatter templates, MCP connectivity (later features on the extension interfaces).
- Find & replace, multiple tabs/documents, split editors.
- Scroll synchronisation between Source and Preview.
- Packaging (DMG, AppImage, MSI) and the three-OS CI matrix (separate features).
- Editing non-Markdown files; creating, renaming or deleting files in the explorer.
- Remote images or any network access from the preview.
- Images above the document's directory (e.g. `../docs/image.png`).

## Akzeptanzkriterien

- **AC-1** After "Open Folder", the explorer shows the folder's sub-directories and only files with the extensions `.md`, `.markdown`, `.mdown` (case-insensitive), sorted with directories first; a folder with 5,000 Markdown files opens without blocking the GUI thread.
- **AC-2** Selecting a Markdown file in the explorer loads it into the Source panel and renders it in the Preview panel.
- **AC-3** The renderer produces GFM HTML for headings, emphasis, strikethrough, fenced and indented code blocks (with `language-<x>` class), tables, task lists, block quotes, links, autolinks, images, horizontal rules and nested lists.
- **AC-4** Raw HTML in a document cannot run code: `<script>`, `<iframe>`, `<style>` and similar tags are filtered, event-handler attributes and `javascript:` URLs never reach the preview.
- **AC-5** Editing the source re-renders the preview only after a debounce of 300 ms (configurable 300–500 ms), never on every keystroke; the preview keeps its scroll position across updates.
- **AC-6** Rendering runs off the GUI thread; if a newer edit arrives while an older render is running, only the newest result is shown.
- **AC-7** Images in the document's directory or its sub-directories are displayed, whether referenced relatively (`images/logo.png`) or by absolute path or `file:` URL; images above the document's directory (`../docs/image.png`, also via symlinks), network/UNC paths (refused without any network access), non-image files and every remote URL are refused by the preview.
- **AC-8** The user can switch between single-panel (Explorer, Preview or Source), two-panel (Preview + Source) and three-panel mode via toolbar, View menu and shortcuts; hidden panels keep their state.
- **AC-9** The panel order is configurable in Preferences (any permutation of the three panels); "Swap" exchanges Preview and Source; a layout change rearranges the existing panel widgets without recreating them.
- **AC-10** Window geometry, maximized state, splitter sizes, panel order, layout mode, last opened folder, theme preference, auto-save delay and preview debounce are persisted and restored on the next start; invalid stored values fall back to defaults.
- **AC-11** The theme follows the system colour scheme by default and can be forced to light or dark; a change of system or preference switches the preview CSS without reloading the document.
- **AC-12** Changed source is saved automatically after an inactivity delay (default 2 s), when switching files and when the application quits; saves are atomic (`QSaveFile`) and run off the GUI thread; the window title marks unsaved changes; a failed save is reported and the changes stay in the editor; if saving fails while switching files or quitting, the switch or quit is held and the user chooses "Save As…", "Discard changes" or "Cancel".
- **AC-13** If the open file changes on disk: without local unsaved changes it is reloaded; with local unsaved changes auto save pauses and the user chooses "Reload from disk" or "Keep my version" (which saves immediately); every save first checks that the file on disk is unchanged since it was last read or written, so the file is never overwritten silently, even if the change notification arrives late. If the file is deleted, the user is informed, the editor content is kept and Save or Save As writes it again.
- **AC-14** Dropping one Markdown file anywhere onto the window (including the Source and Preview panels) opens it; if it lies outside the opened folder, its folder becomes the new root; dropping directories, several files or other files is refused.
- **AC-15** Clicking an external link in the preview opens it in the system browser; clicking a link to a local Markdown file inside the opened folder opens it in TriMark; in-page `#anchor` links scroll the preview; the preview itself never navigates away and never opens a new window (also not via middle-click or `target="_blank"`).
- **AC-16** Files are read and written as UTF-8; a UTF-8 BOM and the file's line endings (LF or CRLF) are preserved on save; a file that is not valid UTF-8 is opened read-only with a warning.
- **AC-17** Menus File (Open Folder, Save, Save As, Reload, Exit), View (Single Panel, Two Panel, Three Panel, Swap, Reset Layout), Settings (Preferences) and Help (About) exist with platform-standard shortcuts; About shows the TriMark, Qt and cmark-gfm versions and the third-party licence notices.
- **AC-18** Toolbar actions (Open Folder, Explorer only, Preview only, Source only, Two Panel, Three Panel, Swap, Reload, Settings) use bundled SVG icons that adapt to light and dark theme.
- **AC-19** A 5 MB Markdown document opens and renders, and typing in it stays responsive (no GUI-thread render).
- **AC-20** All user-visible strings are translatable; German and English translations are complete; the UI language follows the system locale with English as fallback.
- **AC-21** Extension interfaces exist for Markdown preprocessors, HTML postprocessors, preview assets (CSS/JS) and commands; the built-in theme CSS is provided through the preview-asset interface; a registered test extension is applied by the render pipeline and its command appears in the UI.

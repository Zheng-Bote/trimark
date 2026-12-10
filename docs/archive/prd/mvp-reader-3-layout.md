---
feature: mvp-reader-3-layout
status: archived
archive-after:
touches: ["src/ui/**", "src/app/**", "src/core/**", "src/widgets/**", "resources/**", "tests/**", "i18n/**", "cmake/**", "CMakeLists.txt", "src/CMakeLists.txt", "README.md", "CHANGELOG.md"]
release: 0.1.0
---

# PRD — MVP 3 — layout, menus, toolbar and settings (`mvp-reader-3-layout`)

## Problem

With three fixed panels TriMark is cramped on small screens and forgets everything on restart. Users need to show one, two or three panels, choose their order, reach every function by menu, toolbar and keyboard, and find their window, layout and preferences as they left them.

## Ziel

Layout modes, configurable panel order and Swap work from toolbar, menus and shortcuts without recreating panels; window state, layout and preferences persist; extension commands appear in the UI.

Part of the TriMark MVP (split of the former feature `mvp-reader` on 2026-12-10). Shared design: `docs/notes/mvp-reader-architecture.md`. Source requirements: the owner's original brief (formerly `data/prompt.md`, removed on 2026-12-10, see git history; its content is fully covered by the PRDs, the shared architecture and the ADRs), as amended by ADR 0002, ADR 0003 and the owner's decisions of 2026-12-10.

## Nutzer

- Developers and technical writers who read and maintain Markdown documentation in project folders, on Linux, macOS and Windows.

## Umfang

- `LayoutState`, `LayoutManager`, Swap, Reset Layout.
- Menus File (Open Folder, Reload, Exit), View, Settings, Help with shortcuts; toolbar with own SVG icons (`IconProvider`).
- `SettingsManager`, `PreferencesDialog`, `AboutDialog` (versions, third-party notices).
- Extension commands as `QAction`s in an "Extensions" menu.

## Nicht-Ziele

- Save / Save As actions, auto save, file watching, drag & drop, translations content (`mvp-reader-4-persistence`).

## Akzeptanzkriterien

- **AC-1** The user can switch between single-panel (Explorer, Preview or Source), two-panel (Preview + Source) and three-panel mode via toolbar, View menu and shortcuts; hidden panels keep their state.
- **AC-2** The panel order is configurable in Preferences (any permutation of the three panels); "Swap" exchanges Preview and Source (in single-panel mode Preview-only ↔ Source-only); "Reset Layout" restores the default; a layout change rearranges the existing panel widgets without recreating them and keeps each panel's size.
- **AC-3** Window geometry, maximized state, panel sizes, panel order, layout mode, last opened folder, theme preference, auto-save delay and preview debounce are persisted and restored on the next start; invalid stored values fall back to defaults.
- **AC-4** Menus File (Open Folder, Reload, Exit), View (Single Panel, Two Panel, Three Panel, Swap, Reset Layout), Settings (Preferences) and Help (About) exist with the shortcuts of the shared architecture, including platform fallbacks; About shows the TriMark, Qt and cmark-gfm versions and the third-party licence notices.
- **AC-5** Toolbar actions (Open Folder, Explorer only, Preview only, Source only, Two Panel, Three Panel, Swap, Reload, Settings) use bundled SVG icons that render with the current palette and device pixel ratio, so they adapt to light and dark theme without being re-assigned.
- **AC-6** Commands registered through `ExtensionRegistry` appear as actions in an "Extensions" menu and trigger their callback.
- **AC-7** The Preferences dialog edits panel order, theme (system/light/dark), auto-save delay (500–60000 ms) and preview debounce (300–500 ms); changes take effect immediately (the auto-save delay is stored and takes effect with `mvp-reader-4-persistence`).
- **AC-8** Reload, Exit and closing the window never discard unsaved changes without asking: with unsaved changes the user confirms or cancels.

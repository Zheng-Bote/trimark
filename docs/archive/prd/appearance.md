---
feature: appearance
status: archived
archive-after:
touches:
  - src/core/**
  - src/widgets/**
  - src/ui/**
  - src/app/**
  - resources/**
  - i18n/**
  - tests/**
  - README.md
  - CHANGELOG.md
  - src/CMakeLists.txt
  - tests/CMakeLists.txt
release: 0.4.0
---

# PRD — App-wide theme and editor font size (`appearance`)

## Problem

The theme preference (System / Light / Dark) only changes the preview. The Explorer, the Contents tab, the source editor, menus and dialogs always follow the operating system, so "Dark" gives a dark preview next to a light editor and explorer. The source editor's font size cannot be changed at all, while the preview has a font size preference. Found by the owner when testing `main` on 2026-12-11.

## Ziel

The theme preference applies to the whole TriMark window, and the source editor gets its own font size preference. Custom colours (`custom-colours`) keep overriding the preview and the editor per panel. Decided by the owner on 2026-12-11.

## Nutzer

- Developers and technical writers who read and maintain Markdown documentation in project folders, on Linux, macOS and Windows.

## Umfang

- "Light" and "Dark" switch TriMark's whole user interface (window, Explorer, Contents, source editor, menus, toolbar, dialogs, preview) to that colour scheme; "System" follows the operating system again.
- A preference "Editor font size" for the source editor, applied immediately and persisted.

## Nicht-Ziele

- Themes beyond light and dark, custom fonts or font families, per-panel themes.
- Changing the operating system's own setting.
- The preview font size (exists since `preview-polish`) and custom colours (`custom-colours`) are unchanged.
- Zooming with keyboard shortcuts.

## Akzeptanzkriterien

- **AC-1** With the theme preference "Dark", the application palette is dark (window and base colours dark, text light) for the whole window, the Explorer, the Contents tab and the source editor, and the preview uses the dark GitHub theme; with "Light" all of them are light; this holds regardless of the operating system's scheme.
- **AC-2** With "System", TriMark follows the operating system's scheme again, including later system switches, and no forced palette or colour scheme remains after switching from "Light" or "Dark" back to "System".
- **AC-3** Changing the theme preference applies immediately, without restart, and is persisted (as today).
- **AC-4** Custom colours of the preview and of the source editor still override the theme for their panel; a panel without custom colours follows the chosen theme, including the default of a partially set panel.
- **AC-5** A preference "Editor font size" (8–32 pt, default: the platform's fixed-width font size) applies immediately to the source editor, keeps the cursor and scroll position, does not change the preview, and is persisted; an invalid stored value falls back to the default.
- **AC-6** All new user-visible strings are translatable and translated into German.

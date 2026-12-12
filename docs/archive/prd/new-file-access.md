---
feature: new-file-access
status: archived
archive-after:
touches:
  - src/widgets/**
  - src/ui/**
  - resources/icons/**
  - i18n/**
  - tests/**
  - README.md
  - CHANGELOG.md
  - docs/arc42.md
  - docs/architecture/**
  - src/CMakeLists.txt
  - tests/CMakeLists.txt
release: 0.4.0
---

# PRD — New Markdown file from the toolbar and the Explorer (`new-file-access`)

## Problem

`file-creation` added File → "New Markdown File…" and Cmd+N/Ctrl+N. On macOS the File menu lives in the global menu bar at the top of the screen, not in the TriMark window, so the owner did not find the command when testing `main` on 2026-12-11: inside the window it is only reachable by the shortcut. The Explorer has no context menu at all.

## Ziel

A new Markdown file can be created from inside the window: with a toolbar button and with a right click in the Explorer, the latter directly in the clicked folder. Decided by the owner on 2026-12-11.

## Nutzer

- Developers and technical writers who maintain Markdown documentation in project folders, on Linux, macOS and Windows, and work mainly with the mouse in the TriMark window.

## Umfang

- A toolbar button for the existing "New Markdown File…" action, with its own icon.
- A context menu in the Explorer's file tree with the entry "New Markdown File…", which creates the file in the clicked folder.

## Nicht-Ziele

- Other context menu entries (rename, delete, new folder, reveal in Finder …).
- A context menu in the "Contents" tab, the preview or the source editor.
- Changes to the name rules, the creation or the opening of the new file (they stay as `file-creation` defines them).

## Akzeptanzkriterien

- **AC-1** The toolbar shows a "New Markdown File" button as its first entry, before "Open Folder". It triggers the same action as File → "New Markdown File…", uses a TriMark icon that follows the light/dark palette like the other toolbar icons, and is enabled exactly while a folder is open.
- **AC-2** A right click in the Explorer's file tree opens a context menu with the entry "New Markdown File…". The target folder is the clicked folder; if a file was clicked, its folder; if the click hits no entry, the opened root folder. The right click does not open a file and does not change the open document.
- **AC-3** Choosing the context menu entry runs the same flow as the menu action (name dialog with retry and cancel, name rules, no overwriting, error messages, select and open the new file, no data loss), only with the target folder from AC-2.
- **AC-4** All new user-visible strings (toolbar tooltip if it differs, context menu entry) are translatable and translated into German.

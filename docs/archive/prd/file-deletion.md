---
feature: file-deletion
status: archived
archive-after:
touches:
  - src/core/**
  - src/widgets/**
  - src/ui/**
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

# PRD — Move a Markdown file to the trash from the Explorer (`file-deletion`)

## Problem

TriMark can create Markdown files (`file-creation`, `new-file-access`), but removing one still needs a file manager or a terminal. Found by the owner when testing `main` on 2026-12-11.

## Ziel

The user removes a Markdown file from the Explorer's context menu. The file goes to the system trash, so it can be restored, and nothing is ever lost without a confirmation. Decided by the owner on 2026-12-11: trash instead of permanent deletion; an open file is closed after deletion.

## Nutzer

- Developers and technical writers who maintain Markdown documentation in project folders, on Linux, macOS and Windows.

## Umfang

- A context menu entry "Move to Trash" for a file in the Explorer's file tree.
- A confirmation dialog, the move to the system trash and, if the file is the open document, closing that document.

## Nicht-Ziele

- Permanent deletion (bypassing the trash), deleting folders, deleting several files at once.
- A keyboard shortcut or a menu-bar entry for deleting.
- Restoring from the trash inside TriMark.

## Akzeptanzkriterien

- **AC-1** A right click on a file in the Explorer's file tree shows the entry "Move to Trash" in addition to "New Markdown File…". A right click on a folder or on no entry does not show it.
- **AC-2** Choosing the entry asks for confirmation, naming the file; the default button is Cancel. Cancelling changes nothing. If the file is the open document and has unsaved changes, the question says so explicitly.
- **AC-3** After confirmation the file is moved to the system trash and disappears from the Explorer; it is never deleted permanently. If the platform has no trash or the move fails, TriMark shows the system's message, and the file, the open document and its unsaved changes stay unchanged.
- **AC-4** If the moved file was the open document, TriMark closes it: editor, preview and "Contents" become empty, Save is disabled, the window title names no file, and no save, auto save or watcher result recreates the file or reopens it. While a save or a load of that document is running, the entry does nothing but say so in the status bar.
- **AC-5** All new user-visible strings are translatable and translated into German.

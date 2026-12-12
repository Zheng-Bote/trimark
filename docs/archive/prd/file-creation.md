---
feature: file-creation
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

# PRD — New Markdown file and version in the status bar (`file-creation`)

## Problem

TriMark can open and edit existing Markdown files, but a new file has to be created outside the application, in a file manager or a terminal. The running version of TriMark is only visible in the About dialog. Found by the owner when testing `main` on 2026-12-11.

## Ziel

The user creates a new Markdown file from the menu, in the folder selected in the Explorer, and starts writing in it at once; the status bar always shows which TriMark version is running. Decided by the owner on 2026-12-11.

## Nutzer

- Developers and technical writers who maintain Markdown documentation in project folders, on Linux, macOS and Windows.

## Umfang

- A menu entry File → "New Markdown File…" (Ctrl+N on Linux/Windows, Cmd+N on macOS) that asks for a file name, creates an empty Markdown file in the target folder, selects it in the Explorer and opens it.
- A permanent indication of the TriMark version in the status bar.

## Nicht-Ziele

- Creating folders, renaming, moving or deleting files.
- File templates or initial content (the new file is empty).
- Creating files outside the opened folder.
- A context menu in the Explorer (may follow later).

## Akzeptanzkriterien

- **AC-1** File → "New Markdown File…" with the standard "New" shortcut is enabled only while a folder is open. The target folder is the folder selected in the Explorer; if a file is selected, its folder; if nothing is selected, the opened root folder.
- **AC-2** The action asks for a file name. ".md" is appended unless the name already ends in ".md" or ".markdown" (case-insensitive). An empty name, a name with a path separator or a character that is invalid in file names on Linux, macOS or Windows (`/ \ : * ? " < > |` or a control character), the names "." and "..", a name with an empty stem (".md") or a Windows reserved device name (`CON`, `PRN`, `AUX`, `NUL`, `COM1`–`COM9`, `LPT1`–`LPT9`, on every platform, also before a further dot or trailing spaces such as "COM1.txt.md" or "CON .md") are rejected with a message, and the dialog can be retried or cancelled; cancelling creates nothing.
- **AC-3** The new file is created empty inside the opened folder. If a file of that name already exists, nothing is overwritten: the user gets a message naming the file, and the existing file is untouched. A file system error (e.g. a read-only folder) is reported with the system's message, and nothing else changes.
- **AC-4** After creation the file is selected in the Explorer and opened in the editor and the preview exactly as if the user had clicked it; unsaved changes of the previously open file are handled as on every file switch (no data loss).
- **AC-5** The status bar permanently shows "TriMark <version>" with the version of the running build (the same version as the About dialog); temporary status messages still appear and do not hide it.
- **AC-6** All new user-visible strings are translatable and translated into German.

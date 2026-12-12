---
feature: trash-symlinks
status: archived
archive-after:
touches:
  - src/ui/MainWindow.cpp
  - src/core/FileCreation.cpp
  - tests/tst_mainwindow.cpp
  - tests/tst_filecreation.cpp
  - docs/archive/**
  - CHANGELOG.md
release: 0.5.0
---

# PRD — Trash judges a symlink by its own location (`trash-symlinks`)

## Problem

The retrospective review of PR #40 and PR #36 (2026-12-12, issue #57) found two defects. "Move to Trash" decided whether an entry lies in the opened folder and whether it is the open document by following a symlink to its target, while the trash itself moves the link. Trashing a link to the open document therefore closed the document and dropped its unsaved changes although the target stayed, and a link to a file outside the folder was offered but silently ignored. "New Markdown File" accepted names like `COM1.txt.md` and `CON .md`, which Windows treats as device names.

## Ziel

The trash decides by the entry it moves, and no new file gets a name Windows cannot create.

## Nutzer

Everyone who keeps symlinks in a documentation folder, and everyone whose folders are also used on Windows.

## Umfang

- `MainWindow::moveFileToTrash`: containment and open-document check by the entry itself.
- `newMarkdownFilePath`: device names judged on the part before the first dot, trailing spaces ignored.
- Errata in the archived specs of `file-deletion` and `file-creation`.

## Nicht-Ziele

- Trashing the target of a link, or offering a choice between link and target.
- Other Windows naming rules (trailing dots of the whole name, length limits).

## Akzeptanzkriterien

- **AC-1** Trashing a symlink to the open document moves only the link; the document, its unsaved text and the target stay, and the confirmation does not warn about unsaved changes.
- **AC-2** A symlink inside the opened folder whose target lies outside is offered and moved (the link only); the target stays and the row disappears from the Explorer.
- **AC-3** A path that names the open document in another spelling on a case-insensitive volume still counts as the open document (warning in the confirmation, document closed after the move).
- **AC-4** New file names whose part before the first dot, without trailing spaces, is a Windows device name (`COM1.txt.md`, `CON .md`, `nul.tar.gz`) are rejected; `notes.con.md` stays valid.

---
feature: new-file-access
status: archived
archive-after:
release: 0.4.0
---

# Plan — New Markdown file from the toolbar and the Explorer (`new-file-access`)

Reihenfolge der Umsetzung. Jede Task nennt das Akzeptanzkriterium, auf das sie einzahlt.

One issue, one branch `feat/new-file-access`, one pull request. The PR builds with `-DTRIMARK_WARNINGS_AS_ERRORS=ON`, passes `ctest` and `sdd gate pre-merge`, updates CHANGELOG, and is reviewed before the human merges. README and architecture documentation follow from the reviewer.

- [x] AC-1 Icon `new-file.svg`, `IconId::NewFile`, resource registration; icon on `newFileAction_` and the action first in the toolbar; tests.
- [x] AC-2 `ExplorerWidget`: custom context menu, `folderAt`, `createContextMenu`, signal `newFileRequested`; tests.
- [x] AC-3 `MainWindow::createNewMarkdownFileIn(folder)`, connection to `newFileRequested`, stale-folder handling; tests.
- [x] AC-4 German translations; CHANGELOG `[Unreleased]` → Added.

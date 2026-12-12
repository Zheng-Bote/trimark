---
feature: file-creation
status: archived
archive-after:
release: 0.4.0
---

# Plan — New Markdown file and version in the status bar (`file-creation`)

Reihenfolge der Umsetzung. Jede Task nennt das Akzeptanzkriterium, auf das sie einzahlt.

One issue, one branch `feat/file-creation`, one pull request. The PR builds with `-DTRIMARK_WARNINGS_AS_ERRORS=ON`, passes `ctest` and `sdd gate pre-merge`, updates CHANGELOG, and is reviewed by Agy before the human merges. README and architecture documentation are written by Agy.

## Tasks

- [x] AC-2 AC-3 `core/FileCreation` (name rules, `createEmptyFile` with `NewOnly`); `tst_filecreation`.
- [x] AC-1 `ExplorerWidget::selectedPath`; test.
- [x] AC-1 AC-2 AC-3 AC-4 Action, handler loop, open and select in `MainWindow`; `tst_mainwindow`.
- [x] AC-5 Permanent version label in the status bar; `tst_mainwindow`.
- [x] AC-6 German translations; CHANGELOG.
- [x] AC-1 AC-2 Review fixes (architect review): pending Explorer selection dropped on user selection, empty stem and Windows reserved names rejected.

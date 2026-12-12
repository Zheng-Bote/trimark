---
feature: file-deletion
status: archived
archive-after:
release: 0.4.0
---

# Plan — Move a Markdown file to the trash from the Explorer (`file-deletion`)

Reihenfolge der Umsetzung. Jede Task nennt das Akzeptanzkriterium, auf das sie einzahlt.

One issue, one branch `feat/file-deletion`, one pull request. The PR builds with `-DTRIMARK_WARNINGS_AS_ERRORS=ON`, passes `ctest` and `sdd gate pre-merge`, updates CHANGELOG, README and arc42, and is reviewed before the human merges.

- [x] AC-3 `core::moveFileToTrash` with path checks, never a permanent delete; `tst_filetrash`.
- [x] AC-4 `DocumentManager::close()` and `documentClosed()`; tests in `tst_documentmanager`.
- [x] AC-1 `ExplorerWidget`: "Move to Trash" for file rows, `trashRequested`, `clearActivePath`; tests.
- [x] AC-2 AC-3 AC-4 `MainWindow`: confirmation and trash handlers, the flow with in-flight refusal and re-check, the "no document" state; tests.
- [x] AC-5 German translations; CHANGELOG `[Unreleased]` → Added; README and arc42 (feature table, `FileTrash` block, `DocumentManager` and `ExplorerWidget`/`MainWindow` rows, runtime bullet).

---
feature: mvp-reader-4-persistence
status: archived
archive-after:
release: 0.1.0
---

# Plan — MVP 4 — saving, file watching, drag & drop and translations (`mvp-reader-4-persistence`)

Reihenfolge der Umsetzung. Jede Task nennt das Akzeptanzkriterium, auf das sie einzahlt.

One issue, one branch `feat/mvp-reader-4-persistence`, one pull request. The PR builds with `-DTRIMARK_WARNINGS_AS_ERRORS=ON`, passes `ctest` and `sdd gate pre-merge`, updates README and CHANGELOG, and is reviewed by Agy before the human merges.

## Tasks

- [x] AC-1 AC-4 AC-5 AC-7 `DocumentManager::save`/`saveAs`, Save/Save As actions, `AutoSaveController`, dirty marker, save before switch and close.
- [x] AC-2 Pre-save check, `QFileSystemWatcher`, self-change detection, conflict dialog, deleted-file handling.
- [x] AC-3 Drag & drop of one Markdown file, forwarding, root switch.
- [x] AC-6 Complete translations, translator installation, `tst_translations`.

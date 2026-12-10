---
feature: mvp-reader-4-persistence
status: archived
archive-after:
touches: ["src/core/**", "src/ui/**", "src/widgets/**", "src/app/**", "i18n/**", "tests/**", "README.md", "CHANGELOG.md", "CMakeLists.txt", "src/CMakeLists.txt", "resources/**", "cmake/**"]
release: 0.1.0
---

# Tech Spec — MVP 4 — saving, file watching, drag & drop and translations (`mvp-reader-4-persistence`)

Setzt das PRD `docs/prd/mvp-reader-4-persistence.md` um. Die Verfassung hat Vorrang; diese Tech Spec darf sie präzisieren, nie lockern.

## Architektur

This feature implements the following sections of the shared architecture `docs/notes/mvp-reader-architecture.md`; they are binding for this feature as part of this Tech Spec: "Document handling" (save, watcher, conflict, auto save, file switch, quit, reload, Save As, title, dialogs), "Menus, settings and dialogs" (Reload and Exit as amended by "Document handling"), "Explorer and drag & drop" (drops), "Schnittstellen" (Save / Save As shortcuts), "Datenmodell" (translations), "Testing conventions".

## Schnittstellen

As specified in the sections named above; no further interfaces.

## Datenmodell

As specified in "Datenmodell" of `docs/notes/mvp-reader-architecture.md`, as far as the sections above use it.

## Umsetzung der Akzeptanzkriterien

| AC | Umsetzung | Test |
|---|---|---|
| AC-1 | `AutoSaveController`, `DocumentManager::save`, `MainWindow::closeEvent` | `tst_autosavecontroller`, `tst_documentmanager`, `tst_mainwindow` |
| AC-2 | `DocumentManager` (watcher, hash, pre-save check), conflict handling in `MainWindow` | `tst_documentmanager`, `tst_mainwindow` |
| AC-3 | `MainWindow` drop handling, editor/preview forwarding | `tst_mainwindow` |
| AC-4 | `TextCodec::encode`, read-only guard in `DocumentManager::save` | `tst_documentmanager` |
| AC-5 | `MainWindow` File menu | `tst_mainwindow` |
| AC-6 | `tr()` everywhere, translators in `Application` | `tst_translations` |
| AC-7 | `DocumentManager` save on its pool | `tst_documentmanager` |

Each test function carries `// mvp-reader-4-persistence AC-<n>: …` in the line directly above it.

## Sicherheit

Strict rule 8 (no data loss): `QSaveFile`, pre-save disk-hash check, `SaveMode` (Auto/Explicit/KeepMine), watch re-added after each save, single conflict dialog, read-only guard, save before switch and close with fallback dialog. No new preview capability.

## Offene Punkte

- None.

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

# Tech Spec — Trash judges a symlink by its own location (`trash-symlinks`)

## Kontext

PRD `docs/prd/trash-symlinks.md`, issue #57. `core::moveFileToTrash` already judges and moves the entry itself (folder canonicalised, last component kept). `MainWindow` used `isInsideRoot` and `samePath`, which canonicalise the whole path and so follow a link.

## Architektur

`src/ui/MainWindow.cpp`, anonymous namespace:
- `entryPath(path)`: canonical parent folder + file name, empty when the folder cannot be canonicalised (as in core).
- `sameEntry(a, b)`: equal entry paths; otherwise, when neither path is a symlink, `samePath` (covers case-insensitive volumes).
- `entryInsideRoot(root, path)`: component-wise containment of `entryPath(path)` in the canonical root.

`moveFileToTrash` uses `entryInsideRoot` and `sameEntry` before and after the dialog. Other callers of `isInsideRoot`/`samePath` (open, save, drops) keep following links, as before.

`src/core/FileCreation.cpp`, `isWindowsReservedName`: the stem's first dot section, trailing spaces removed, upper-cased, against the reserved set.

## Schnittstellen

No public interface changes.

## Datenmodell

None.

## Umsetzung der Akzeptanzkriterien

| AC | Test |
|---|---|
| AC-1 | `tst_mainwindow::trashingASymlinkKeepsTheOpenTarget` (skipped on Windows) |
| AC-2 | `tst_mainwindow::trashingASymlinkToAnOutsideFileMovesTheLink` (skipped on Windows) |
| AC-3 | `tst_mainwindow::trashingTheOpenDocumentInAnotherCaseClosesIt` (skipped on case-sensitive volumes) |
| AC-4 | `tst_filecreation::rejectsWindowsReservedDeviceNames`, `acceptsNamesThatOnlyLookReserved` |

## Sicherheit

Narrows what the trash can affect: never the open document through a link. Core validation is unchanged.

## Offene Punkte

A document opened through a link keeps the link as its path; trashing the target leaves the document open and the watcher reports the missing file, as for any external deletion.

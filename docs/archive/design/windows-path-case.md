---
feature: windows-path-case
status: archived
archive-after:
touches:
  - src/core/FileIdentity.cpp
  - src/core/FileIdentity.hpp
  - src/core/DocumentManager.cpp
  - src/widgets/ExplorerWidget.cpp
  - src/ui/MainWindow.cpp
  - src/CMakeLists.txt
  - tests/**
  - docs/arc42.md
  - CHANGELOG.md
release: 0.5.1
---

# Tech Spec — One file in two spellings (`windows-path-case`)

## Kontext

PRD `docs/prd/windows-path-case.md`, issue #67. PR #66 corrected `samePath` in `src/ui/MainWindow.cpp`: canonical paths that are equal except for case are the same file when `std::filesystem::equivalent` confirms it. `DocumentManager::saveAs` and `ExplorerWidget::activateIndex` have comparisons of their own.

## Architektur

New unit `core::FileIdentity` (QtCore and the standard library only). `samePath`, `entryPath` and `sameEntry` move there from the anonymous namespace of `MainWindow.cpp`; `entryInsideRoot` stays in `MainWindow.cpp` and uses `entryPath`.

- `samePath` keeps the behaviour of PR #66: equal absolute paths, equal canonical paths, or canonical paths equal except for case and confirmed by `std::filesystem::equivalent`. The case check comes first, so hard links with different names stay different files.
- `sameEntry` never follows a link in the last component. New: a symlink and a file that is no symlink are different entries. Two existing symlinks are the same entry only if the folders are the same (`samePath`), the names are equal except for case, and the folder lists exactly one entry with that name in any case. `equivalent` cannot decide this, because it follows links.

`DocumentManager::saveAs` replaces its `sameFile` expression with `samePath(target, current_.path)`. The request is then no Save As, so the existing hash check runs before the write. `ExplorerWidget::activateIndex` compares with `sameEntry`, so a click on a link to the open document still activates the link as before.

The added file-system calls run only when two paths differ in nothing but case. They run where `canonicalFilePath()` is already called today.

## Schnittstellen

```cpp
namespace trimark::core {
/** True when both paths name the same file; symlinks are followed. */
[[nodiscard]] bool samePath(const QString& first, const QString& second);
/** The entry itself: canonical folder plus file name; empty when the folder is gone. */
[[nodiscard]] QString entryPath(const QString& path);
/** True when both paths name the same directory entry; a link is not its target. */
[[nodiscard]] bool sameEntry(const QString& first, const QString& second);
}
```

No signal, setting or file format changes.

## Datenmodell

None.

## Umsetzung der Akzeptanzkriterien

| AC | Test |
|---|---|
| AC-1 | `tst_documentmanager`: change the file externally, `saveAs` with the other spelling, expect `saveConflict` and unchanged bytes (skipped on case-sensitive volumes) |
| AC-2 | `tst_documentmanager`: `a.md` and `A.md` as two files (skipped on case-insensitive volumes); `tst_fileidentity` |
| AC-3 | `tst_mainwindow`: open a symlink, trash it in the other spelling (skipped without symlinks or on case-sensitive volumes) |
| AC-4 | `tst_explorerwidget`: active path in the other spelling, activate the row, no signal |

The CI matrix covers both kinds of volume: Linux is case-sensitive, Windows and macOS are not. macOS returns the case on disk, so only the Windows job shows the original defect. The Windows runner may refuse to create symlinks; then AC-3 runs on macOS only.

## Sicherheit

No path is accepted that was refused before. Save As becomes stricter: it checks for external changes in one more case. Errors of the file-system calls count as "not the same file"; for Save As this keeps today's behaviour.

## Offene Punkte

- After such a Save As the document carries the spelling the user typed, as it does today for any path to the open file.

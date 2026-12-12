---
feature: trash-symlinks
status: archived
archive-after:
release: 0.5.0
---

# Plan — Trash judges a symlink by its own location (`trash-symlinks`)

Branch `fix/trash-symlinks`, issue #57, PR #58. Code and tests by the architect, CHANGELOG by agy, review by OpenCode.

- [x] AC-1, AC-2, AC-3 `MainWindow`: `entryPath`, `sameEntry`, `entryInsideRoot`; tests in `tst_mainwindow`.
- [x] AC-4 `isWindowsReservedName` on the first dot section; tests in `tst_filecreation`.
- [x] AC-1, AC-2, AC-3, AC-4 CHANGELOG entry under [Unreleased].

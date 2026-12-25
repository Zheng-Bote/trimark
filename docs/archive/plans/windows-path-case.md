---
feature: windows-path-case
status: archived
archive-after:
release: 0.5.1
---

# Plan — One file in two spellings (`windows-path-case`)

Branch `fix/windows-path-case`, issue #67, one pull request. Code by the architect, tests and CHANGELOG by OpenCode, review by agy.

- [x] AC-1, AC-2 `core::FileIdentity` with `samePath`, `entryPath` and `sameEntry`; `DocumentManager::saveAs` uses it; tests in `tst_fileidentity` and `tst_documentmanager`.
- [x] AC-3 `MainWindow` uses the shared functions; `sameEntry` recognises a symlink in another spelling; test in `tst_mainwindow`.
- [x] AC-4 `ExplorerWidget::activateIndex` compares with `sameEntry`; test in `tst_explorerwidget`.
- [x] AC-1, AC-2, AC-3, AC-4 CHANGELOG entry under [Unreleased], arc42 (building blocks of `core`).

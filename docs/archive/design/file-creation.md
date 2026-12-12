---
feature: file-creation
status: archived
archive-after:
touches:
  - src/core/**
  - src/widgets/**
  - src/ui/**
  - i18n/**
  - tests/**
  - README.md
  - CHANGELOG.md
  - src/CMakeLists.txt
  - tests/CMakeLists.txt
release: 0.4.0
---

# Tech Spec — New Markdown file and version in the status bar (`file-creation`)

Setzt das PRD `docs/prd/file-creation.md` um. Die Verfassung hat Vorrang; diese Tech Spec darf sie präzisieren, nie lockern.

## Architektur

Builds on the shared design `docs/notes/mvp-reader-architecture.md` (sections on `MainWindow` orchestration, injectable dialog handlers and file switching). No new dependency, no extension interface change, no preview change, hence no ADR.

**Name rules and creation live in `core`, pure and unit-tested.** New `src/core/FileCreation.{hpp,cpp}` (QtCore only):

- `enum class NewFileError { EmptyName, InvalidName, OutsideRoot, AlreadyExists, IoError }`.
- `std::expected<QString, NewFileError> newMarkdownFilePath(const QString& rootFolder, const QString& targetFolder, const QString& name)`: trims nothing silently (leading/trailing spaces are kept as typed, except that an all-whitespace name is `EmptyName`); rejects `.`/`..`, path separators and `/ \ : * ? " < > |` plus control characters as `InvalidName`; for portability also rejects as `InvalidName` a name whose file stem (the part before the Markdown suffix) is empty (`.md`, `.markdown`) or is a Windows reserved device name (`CON`, `PRN`, `AUX`, `NUL`, `COM1`–`COM9`, `LPT1`–`LPT9`, case-insensitive, judged on the part before the first dot without trailing spaces, so `COM1.txt.md` and `CON .md` are rejected too; erratum 2026-12-12), on every platform, so documentation folders stay usable on Windows; appends `.md` unless the suffix is `.md` or `.markdown` (case-insensitive); returns the absolute clean path. The result must lie inside `rootFolder` (canonical comparison with the existing `PathGuard` rules), else `OutsideRoot`.
- `struct CreateFailure { NewFileError error; QString systemMessage; }` and `std::expected<void, CreateFailure> createEmptyFile(const QString& path)`: opens with `QIODevice::WriteOnly | QIODevice::NewOnly`, so an existing file is never truncated, even under a race; an existing file gives `AlreadyExists`, any other failure `IoError` with `QFile::errorString()`. An empty file needs no atomic save; the constitution's `QSaveFile` rule applies to saving content, which goes through the existing save path afterwards.

**Explorer.** `ExplorerWidget` gains `QString selectedPath() const` (source-model path of the current index, empty if none). `setActivePath(path)` must also work for a file the `QFileSystemModel` has not loaded yet: if the index is not valid, the widget remembers the path as pending and selects it when the model reports it (`directoryLoaded` / `rowsInserted`); a newer `setActivePath` replaces a pending one, and any selection by the user (click, keyboard navigation, `fileActivated`) or a new folder drops it, so a late model update never moves the selection away from what the user chose.

**MainWindow.**

- New action `newFileAction_` "&New Markdown File…" with `QKeySequence::New`, first entry of the File menu; enabled exactly while a folder is open (same place where other folder-dependent actions are enabled).
- Target folder: `selectedPath()` → the folder itself if it is a directory, its parent if it is a file, the root if empty.
- Name input through a new injectable handler `using NewFileNameHandler = std::function<std::optional<QString>(const QString& folder, const QString& error)>` (default: `QInputDialog::getText` with title "New Markdown File", label naming the target folder relative to the root, and the previous error message shown above the field when retrying). Loop: ask → validate → on `EmptyName`/`InvalidName`/`OutsideRoot`/`AlreadyExists` ask again with the message; cancel ends without effect. `IoError` ends the flow and shows the system message in the status bar (no new prompt, because retrying the same folder would fail the same way).
- On success: `openFile(path)` — the same path as an Explorer click, so dirty-document handling, auto save and conflicts behave as on every file switch (AC-4) — and `explorer->setActivePath(path)`.

**Status bar version.** `MainWindow` adds a `QLabel` (object name `versionLabel`) with `tr("TriMark %1").arg(core::applicationVersion())` via `statusBar()->addPermanentWidget`, so `showMessage` texts appear on the left and never replace it.

## Schnittstellen

- `core/FileCreation.hpp`: `NewFileError`, `CreateFailure`, `newMarkdownFilePath`, `createEmptyFile`. User-visible messages for the errors are built in `MainWindow` with `tr()`, not in `core`.
- `ExplorerWidget`: `QString selectedPath() const`.
- `MainWindow`: `setNewFileNameHandler(NewFileNameHandler)`; action object name `newFileAction`.

## Datenmodell

No new settings.

## Umsetzung der Akzeptanzkriterien

| AC | Umsetzung | Test |
|---|---|---|
| AC-1 | action, enablement, target folder rule | `tst_mainwindow` (disabled without folder; target = selected folder / parent of selected file / root), `tst_explorerwidget` (new; `selectedPath`; `setActivePath` for a file created after the folder was loaded) |
| AC-2 | `newMarkdownFilePath`, handler loop | `tst_filecreation` (suffix rules incl. `.MD`/`.markdown`, every forbidden character, `.`/`..`, whitespace-only, `../x` outside root), `tst_mainwindow` (invalid name → handler called again with message; cancel → no file) |
| AC-3 | `createEmptyFile` with `NewOnly` | `tst_filecreation` (empty file created; existing file with content untouched → `AlreadyExists`; read-only folder → `IoError` with message, skipped where the platform/user cannot make a folder read-only, e.g. root), `tst_mainwindow` (existing name → message, content unchanged) |
| AC-4 | `openFile` + `setActivePath` | `tst_mainwindow` (new file is the current document, selected in the Explorer; a dirty previous document is saved/handled as on a switch, no data loss) |
| AC-5 | permanent `versionLabel` | `tst_mainwindow` (label text equals "TriMark " + `applicationVersion()`; still visible after `showMessage`) |
| AC-6 | `tr()` | `tst_translations` |

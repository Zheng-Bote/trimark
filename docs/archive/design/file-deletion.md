---
feature: file-deletion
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
  - docs/arc42.md
  - docs/architecture/**
  - src/CMakeLists.txt
  - tests/CMakeLists.txt
release: 0.4.0
---

# Tech Spec — Move a Markdown file to the trash from the Explorer (`file-deletion`)

## Kontext

PRD: `docs/prd/file-deletion.md`. Builds on `new-file-access` (Explorer context menu) and the save invariants of the shared design (`docs/notes/mvp-reader-architecture.md`). Constitution rule 8 (no data loss) is met by using the system trash only and by refusing to act while a save or load is running. No new dependency, no ADR: `QFile::moveToTrash` is part of QtCore.

## Architektur

**core — `FileTrash` (new, QtCore only).**
- `std::expected<void, QString> moveFileToTrash(const QString& rootFolder, const QString& path)`: refuses (with a message) an empty or lexically rejected path (`PathGuard`), a relative path, a path that is not an existing regular file or symlink, and a path outside `rootFolder` (the same component-wise canonical containment as `newMarkdownFilePath`; for a symlink the link's own location counts, the link itself is trashed, never its target). Then `QFile::moveToTrash(path)`; on failure returns `QFile::errorString()` or a generic "The file could not be moved to the trash." if Qt gives none. Never falls back to `remove()`.

**core — `DocumentManager::close()` (new).**
- `[[nodiscard]] bool close()`: returns `false` and changes nothing while `isSaveInFlight()` or `isLoadInFlight()`. Otherwise it bumps `generation_`, `saveGeneration_` and `documentGeneration_` (so any late load, save or watch outcome is stale), drops the deferred save and read retry, removes the watched path, clears the current path, text and `diskHash`, sets dirty to false (emitting `dirtyChanged(false)` if it was dirty) and emits the new signal `documentClosed()`. `save()` and `saveAs()` with no current document do nothing (verify; add the guard if missing).

**widgets — `ExplorerWidget`.**
- `createContextMenu(pos)` adds "Move to Trash" (`tr()`, object name `explorerTrashAction`) after a separator, only when the position hits a file row (not a folder, not empty space); triggering emits the new signal `trashRequested(const QString& path)` with the path captured at build time.
- `ExplorerWidget::clearActivePath()` (or `setActivePath({})`) deselects without emitting `fileActivated` (used after closing).

**ui — `MainWindow`.**
- New injectable handler `using TrashConfirmationHandler = std::function<bool(const QString& path, bool hasUnsavedChanges)>` (default: `QMessageBox` question titled "Move to Trash", text "Move \"%1\" to the trash?" plus, if dirty, "Its unsaved changes will be lost."; buttons "Move to Trash" and Cancel, Cancel default and Escape). Also `using TrashFunction = std::function<std::expected<void, QString>(const QString& root, const QString& path)>` set by `setTrashFunction`, defaulting to `core::moveFileToTrash`; tests inject it so no test ever touches the user's real trash.
- Slot `moveFileToTrash(const QString& path)` connected to `trashRequested`:
  1. No root or path outside the root → nothing. Containment is judged by the entry itself, like `core::moveFileToTrash`: for a symlink the link's own location counts, never its target (erratum 2026-12-12: the first version used the target-resolving `isInsideRoot`, so a link to an outside file was offered but silently ignored).
  2. `isOpen` compares the entry itself with the current document (folder canonicalised, last component not resolved), so trashing a symlink to the open document moves only the link and leaves the document open (erratum 2026-12-12: the first version used `samePath`, which resolves links, and closed the document with its unsaved changes although only the link was moved). A document opened through a link keeps the link as its path; trashing the target then leaves the document open, and the file watcher reports the missing file as for any external deletion. If `isOpen` and a save or load is in flight → status message "The file is being saved or loaded. Try again in a moment." and return.
  3. Ask through the handler (modal-dialog bookkeeping and `QPointer` guard as for the other dialogs; `finishModalDialogs()` after a cancel). Cancel → return.
  4. Re-check after the dialog: root unchanged, and if `isOpen` the same document is still current and no save/load started meanwhile; otherwise status message as in step 2 and return.
  5. Call the trash function. Failure → status bar shows the message (8 s); nothing else changes.
  6. Success and `isOpen` → `autoSaveController_->cancelPending()`, clear deferred external change, `documentManager_.close()`, then the "no document" state: editor cleared and read-only, preview and outline cleared, Save/Save As/Reload disabled as at start-up without a file, window title updated, `explorer_->clearActivePath()`. Reuse whatever state the window already has before the first file is opened; do not invent a second one.
  7. Status message "Moved \"%1\" to the trash." (5 s).

## Schnittstellen

- `core::moveFileToTrash(root, path)`, `core::DocumentManager::close()`, signal `documentClosed()`.
- `widgets::ExplorerWidget`: signal `trashRequested(QString)`, `clearActivePath()`.
- `ui::MainWindow`: `setTrashConfirmationHandler`, `setTrashFunction`.

## Datenmodell

None. No new settings.

## Umsetzung der Akzeptanzkriterien

- **AC-1** — `tst_explorerwidget`: `createContextMenu` on a file row contains `explorerTrashAction`; on a folder row and on empty space it does not; triggering emits `trashRequested(path)` and no `fileActivated`.
- **AC-2** — `tst_mainwindow`: the confirmation handler receives the path and `hasUnsavedChanges` (false/true); cancel leaves the file, the document and the trash function untouched (trash function not called).
- **AC-3** — `tst_filetrash` (new): refusals for empty, relative, missing, directory and outside-root paths, without calling `QFile::moveToTrash` (the real move is only exercised when `TRIMARK_TEST_REAL_TRASH=1` is set, otherwise that one test skips); `tst_mainwindow`: an injected failing trash function shows the message and keeps the file, the open document and its dirty text.
- **AC-4** — `tst_documentmanager`: `close()` refuses while a save or load is in flight; after `close()` a late save/load/watch outcome changes nothing, `currentPath()` is empty, `isDirty()` false, `documentClosed` emitted once, `save(Auto)`/`save(Explicit)` write nothing. `tst_mainwindow`: trashing the open dirty document closes it (editor empty and read-only, Save disabled, title without file, no file recreated after the auto-save delay); with a save in flight the entry only shows the status message.
- **AC-5** — `tst_translations`: German for the context entry, the dialog texts and the status messages.

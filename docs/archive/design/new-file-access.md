---
feature: new-file-access
status: archived
archive-after:
touches:
  - src/widgets/**
  - src/ui/**
  - resources/icons/**
  - i18n/**
  - tests/**
  - CHANGELOG.md
  - src/CMakeLists.txt
release: 0.4.0
---

# Tech Spec — New Markdown file from the toolbar and the Explorer (`new-file-access`)

## Kontext

PRD: `docs/prd/new-file-access.md`. Builds on `file-creation` (`docs/design/file-creation.md`): `core::newMarkdownFilePath`, `core::createEmptyFile`, `MainWindow::createNewMarkdownFile`, `NewFileNameHandler`, `ExplorerWidget::setActivePath`. No new dependency, no ADR.

## Architektur

**Icon.** New `IconId::NewFile` with the resource name `new-file` and a new `resources/icons/new-file.svg` in the style of the existing icons (24×24 viewBox, `fill="none"`, `stroke="currentColor"`, stroke width 1.8, round caps/joins): a document outline with a folded corner and a plus sign. Registered in `src/CMakeLists.txt` next to the other icons and in the `IconProvider` name table, so `iconIdFromName("new-file")` works as well.

**Toolbar.** `MainWindow` sets `IconProvider::icon(IconId::NewFile)` on `newFileAction_` (the menu shows it too, like the other actions with icons) and adds `newFileAction_` to the main toolbar as the first action, before `openFolderAction_`. Enabling stays in `updateRootActions()`.

**Explorer context menu (widgets).** `ExplorerWidget` sets `Qt::CustomContextMenu` on its tree view and handles `customContextMenuRequested(pos)`:
- `[[nodiscard]] QString folderAt(const QPoint& viewportPos) const` — the clicked folder, the folder of a clicked file, or the root path when the position hits no entry; empty when no folder is open.
- `[[nodiscard]] std::unique_ptr<QMenu> createContextMenu(const QPoint& viewportPos)` — builds the menu with one action "New Markdown File…" (`tr()`, object name `explorerNewFileAction`); triggering it emits `newFileRequested(folder)` with the folder from `folderAt` captured at build time. Returns `nullptr` when no folder is open.
- The handler calls `createContextMenu` and `exec`s it at `view->viewport()->mapToGlobal(pos)`; it is guarded with `QPointer` against the widget being deleted while the menu runs. The right click neither activates an entry nor emits `fileActivated`, and it does not change the current index (Qt's default right-click selection behaviour of `QTreeView` is acceptable only if it emits no `fileActivated`; the pending-selection rule of `file-creation` treats it as a user selection).
- New signal `void newFileRequested(const QString& folder);`. The widget creates no file itself; it knows nothing of name rules.

**MainWindow (ui).** `createNewMarkdownFile()` becomes `createNewMarkdownFileIn(const QString& folder)` with the whole flow of `file-creation` unchanged; the action slot calls it with `newFileTargetFolder()`, and `connect(explorer_, &ExplorerWidget::newFileRequested, this, &MainWindow::createNewMarkdownFileIn)`. Before the name dialog, a folder that is no longer inside `rootPath_` (the root may have changed while the menu was open) is ignored without a message, using `isInsideRoot`, which now counts the root itself as inside; `core::newMarkdownFilePath` still validates every name against `rootPath_` (the folder may also have been removed meanwhile). An empty folder or no open root does nothing.

## Schnittstellen

- `ui::IconId::NewFile` (`"new-file"`).
- `widgets::ExplorerWidget::folderAt(const QPoint&) const`, `createContextMenu(const QPoint&)`, signal `newFileRequested(const QString&)`.
- `ui::MainWindow::createNewMarkdownFileIn(const QString&)` (private slot).

## Datenmodell

None. No new settings.

## Umsetzung der Akzeptanzkriterien

- **AC-1** — `tst_mainwindow`: the main toolbar's first action is `newFileAction`, it has a non-null icon, and it is disabled without and enabled with an open folder; `tst_iconprovider` (or the existing icon test): `new-file` resolves to `IconId::NewFile` and renders a non-null pixmap.
- **AC-2** — `tst_explorerwidget`: `folderAt` for a folder row, a file row (its folder) and a position below the last row (the root); `createContextMenu` contains `explorerNewFileAction`, returns `nullptr` without a folder, and building or triggering it emits no `fileActivated`.
- **AC-3** — `tst_mainwindow`: triggering the context action for a subfolder with an injected `NewFileNameHandler` creates the file in that subfolder, opens and selects it; a cancelled name creates nothing; a stale folder outside the current root creates nothing.
- **AC-4** — `tst_translations`: the German translation of the context menu entry (and tooltip, if separate).

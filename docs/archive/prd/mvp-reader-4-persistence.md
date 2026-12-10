---
feature: mvp-reader-4-persistence
status: archived
archive-after:
touches: ["src/core/**", "src/ui/**", "src/widgets/**", "src/app/**", "i18n/**", "tests/**", "README.md", "CHANGELOG.md", "CMakeLists.txt", "src/CMakeLists.txt", "resources/**", "cmake/**"]
release: 0.1.0
---

# PRD — MVP 4 — saving, file watching, drag & drop and translations (`mvp-reader-4-persistence`)

## Problem

TriMark can display and edit documents but cannot keep the edits. Saving must be automatic yet never lose data, even when other programs change or delete the file; users also expect to drop files onto the window and to use the application in German or English.

## Ziel

Edits are saved automatically and explicitly, atomically and off the GUI thread; external changes and deletions are detected and resolved without silent overwrites; single Markdown files can be dropped onto the window; the UI is fully translated into German and English.

Part of the TriMark MVP (split of the former feature `mvp-reader` on 2026-12-10). Shared design: `docs/notes/mvp-reader-architecture.md`. Source requirements: the owner's original brief (formerly `data/prompt.md`, removed on 2026-12-10, see git history; its content is fully covered by the PRDs, the shared architecture and the ADRs), as amended by ADR 0002, ADR 0003 and the owner's decisions of 2026-12-10.

## Nutzer

- Developers and technical writers who read and maintain Markdown documentation in project folders, on Linux, macOS and Windows.

## Umfang

- `DocumentManager::save`/`saveAs` (asynchronous, `QSaveFile`, pre-save disk-hash check, read-only guard), `AutoSaveController`.
- File menu entries Save and Save As; dirty marker; save before file switch and before close with fallback dialog.
- `QFileSystemWatcher`, self-change detection, conflict dialog, deleted-file handling.
- Drag & drop of one Markdown file, forwarded from editor and preview.
- Complete `i18n/trimark_de.ts` and `i18n/trimark_en.ts`, translator installation.
- README platform notes.

## Nicht-Ziele

- Packaging (DMG, AppImage, MSI) and the three-OS CI matrix (separate features).
- Find & replace, tabs, scroll synchronisation.
- Architecture documentation (`docs/arc42.md`, diagrams): written by the architect separately.

## Akzeptanzkriterien

- **AC-1** Changed source is saved automatically after an inactivity delay (default 2 s), when switching files and when the application quits; saves are atomic (`QSaveFile`) and run off the GUI thread; the window title marks unsaved changes; a failed save is reported and the changes stay in the editor; if saving fails while switching files or quitting, the switch or quit is held and the user chooses "Save As…", "Discard changes" or "Cancel".
- **AC-2** If the open file changes on disk: without local unsaved changes it is reloaded; with local unsaved changes auto save pauses and the user chooses "Reload from disk" or "Keep my version" (which saves immediately); every save first checks that the file on disk is unchanged since it was last read or written, so the file is never overwritten silently, even if the change notification arrives late; only one conflict dialog is shown at a time. If the file is deleted, the user is informed, the editor content is kept and Save or Save As writes it again; auto save never recreates a deleted file.
- **AC-3** Dropping one Markdown file anywhere onto the window (including the source and preview panels) opens it; if it lies outside the opened folder, its folder becomes the new root; dropping directories, several files or other files is refused.
- **AC-4** Saving preserves the document's UTF-8 BOM and line endings (LF or CRLF); a read-only document (invalid UTF-8) is never written.
- **AC-5** The File menu has Save and Save As with the shortcuts of the shared architecture (Save As fallback Ctrl+Shift+S).
- **AC-6** All user-visible strings are translatable; German and English translations are complete; the UI language follows the system locale with English as fallback.
- **AC-7** Saving a 5 MB document runs off the GUI thread; typing stays responsive while it is saved.

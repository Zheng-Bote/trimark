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

# PRD — One file in two spellings (`windows-path-case`)

## Problem

On Windows a file can be addressed in any letter case, and Qt's canonical path keeps the case it was asked with. TriMark compares canonical paths exactly in several places and takes `note.md` and `NOTE.md` for two files. The first CI run on Windows and the review of PR #66 (2026-12-25) found the effects:

- "Save As" to the open document in another spelling counts as a save to a different file. The check for external changes is skipped, so a change made by another program is overwritten without a message. This breaks strict rule 8 of the constitution (no silent overwrite). The defect is part of 0.5.0. It was found by reading the code and has not been reproduced on Windows yet.
- "Move to Trash" does not recognise the open document when it is a symlink addressed in another spelling. The warning about unsaved changes is missing and the document stays open. For ordinary files PR #66 fixes this.
- A click in the Explorer on the open document emits a needless activation when the spelling differs. No data is at risk.

## Ziel

TriMark decides in one place whether two paths name the same file, and the answer does not depend on the spelling when the file system ignores it.

## Nutzer

Everyone on Windows, and everyone on another case-insensitive volume whose canonical paths keep the given spelling.

## Umfang

- One shared comparison in `core`, used by `DocumentManager`, `ExplorerWidget` and `MainWindow`.
- "Save As", "Move to Trash" for symlinks, and Explorer activation.

## Nicht-Ziele

- Changing the letter case of a file name through "Save As".
- The containment checks of `ResourcePolicy`, `LinkPolicy` and `PathGuard`: a different spelling can only make them refuse more, never less.
- Treating hard links with different names as one file.
- Unicode normalisation differences between file systems.

## Akzeptanzkriterien

- **AC-1** "Save As" to the open document in another spelling on a case-insensitive volume is a save of the open document: when the file was changed by another program, the conflict is reported and the file on disk stays unchanged.
- **AC-2** On a case-sensitive volume, two files whose names differ only in case stay two files: "Save As" from one to the other writes the target and leaves the source unchanged.
- **AC-3** "Move to Trash" on a symlink that is the open document, addressed in another spelling on a case-insensitive volume, warns about unsaved changes and closes the document after the move. The target of the link stays.
- **AC-4** Activating the open document in the Explorer does not emit `fileActivated` again when the two paths differ only in spelling on a case-insensitive volume.

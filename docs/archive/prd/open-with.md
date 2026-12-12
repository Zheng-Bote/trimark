---
feature: open-with
status: archived
archive-after:
touches:
  - src/main.cpp
  - src/app/**
  - src/ui/**
  - src/CMakeLists.txt
  - CMakeLists.txt
  - resources/macos/**
  - trimark.desktop
  - i18n/**
  - tests/**
  - README.md
  - CHANGELOG.md
  - docs/arc42.md
  - docs/architecture/**
release: 0.5.0
---

# PRD — Open Markdown files with TriMark from the file manager (`open-with`)

## Problem

TriMark can only open a file from inside the app (Explorer, File → Open, drag and drop). Users who find a Markdown file in Finder, Dolphin or Windows Explorer cannot open it with TriMark: TriMark is not offered under "Open with", and it ignores a path passed on the command line. Requested by the owner on 2026-12-12.

## Ziel

"Open with TriMark" from the file manager opens the file in TriMark, in the already running window if there is one (ADR 0005).

## Nutzer

People who keep Markdown documentation in folders and browse them with the system file manager.

## Umfang

- Markdown paths as command-line arguments and the macOS open-document event.
- A single running instance on Linux and Windows: a second start hands its file to the running window.
- Registration as a candidate application for Markdown on macOS (`Info.plist`) and Linux (`trimark.desktop`).

## Nicht-Ziele

- Becoming the default application for Markdown, or changing file associations at run time.
- The Windows installer and its registry entries (follow-up when the installer script is in the repository).
- Several windows or tabs; opening folders from the file manager; non-Markdown files.
- Command-line options beyond file paths.

## Akzeptanzkriterien

- **AC-1** Started with a Markdown file path as argument (`TriMark /path/doc.md`, relative paths resolved against the working directory), TriMark opens that file: if it lies outside the restored root folder, the file's folder becomes the root; the file is selected in the Explorer and shown in editor and preview. Several paths open the first Markdown file. A missing file or a non-Markdown file opens nothing and shows a status-bar message naming it; TriMark still starts normally.
- **AC-2** A `QFileOpenEvent` for a Markdown file (macOS Finder, "Open with" or drag onto the Dock icon) opens it the same way, both at start-up and while TriMark runs.
- **AC-3** While TriMark runs, starting it again with a file path (Linux, Windows) hands the path to the running instance and the new process exits with code 0 without showing a window; the running window opens the file, comes to the front and is activated. Started again without a file, it only activates the running window. If no instance runs, the process starts normally and becomes the instance that later starts reach.
- **AC-4** Opening a file from outside while the current document has unsaved changes behaves exactly like switching documents in the Explorer: the edits are saved first, then the file opens; if that save fails, the save-failure dialog decides, and "Cancel" keeps the current document and the root unchanged.
- **AC-5** The instance channel only accepts its own protocol from the same user: a message without the protocol line, longer than 64 KiB, or with relative, non-existing, non-Markdown or lexically rejected paths opens nothing; no path is ever executed or written. A stale socket left by a crashed instance does not prevent the next start from becoming the instance.
- **AC-6** macOS: the built `TriMark.app` declares Markdown (`net.daringfireball.markdown`, extensions `md`, `markdown`, `mdown`) as a document type with role Editor and rank Alternate, and keeps all keys of Qt's default `Info.plist` (identifier, version, icon). Linux: `trimark.desktop` declares `MimeType=text/markdown;text/x-markdown;` and `Exec=TriMark %F` and passes `desktop-file-validate` where available.
- **AC-7** New user-visible strings use `tr()` and are translated in `i18n/trimark_de.ts` and `i18n/trimark_en.ts`.
- **AC-8** README describes "Open with TriMark" for macOS and Linux and the Windows interim path ("Open with → Choose another app"); arc42 records ADR 0005, the single-instance channel and the registrations.

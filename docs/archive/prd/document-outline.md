---
feature: document-outline
status: archived
archive-after:
touches:
  - src/core/**
  - src/extensions/**
  - src/widgets/**
  - src/ui/**
  - src/app/**
  - resources/**
  - i18n/**
  - tests/**
  - README.md
  - CHANGELOG.md
  - src/CMakeLists.txt
  - tests/CMakeLists.txt
  - docs/design/preview-polish.md
  - docs/notes/mvp-reader-architecture.md
release: 0.2.0
---

# PRD — Document outline — Files and Contents tabs (`document-outline`)

## Problem

Long documents (specifications, architecture documents such as `docs/arc42.md`) have many sections, and TriMark offers no way to see their structure or to jump to a section: the reader scrolls the preview and the source separately until they find it. In-page links (`[see](#setup)`) in the preview do nothing either, because headings carry no anchors.

## Ziel

The Explorer panel can switch between the file tree and a table of contents of the open document. A click on a heading brings both the preview and the source to that section. Decided by the owner on 2026-12-10, after `preview-polish`.

## Nutzer

- Developers and technical writers who read and maintain long Markdown documents, on Linux, macOS and Windows.

## Umfang

- Two tabs "Files" and "Contents" in the Explorer panel; menu entries with shortcuts; the chosen tab is remembered.
- "Contents" shows the headings H1–H6 of the open document as a tree that follows the text while typing.
- Activating a heading scrolls the preview to the heading and the source editor to its line.
- Headings in the preview get GitHub-style anchors, so in-page links work.

## Nicht-Ziele

- A table of contents across all files of the folder, or a search.
- Highlighting the current section while the user scrolls (scroll sync).
- Inserting a table of contents into the document, or numbering headings.
- Editing the document through the outline (drag and drop of sections, renaming).
- A fourth panel or a change of the layout modes.

## Akzeptanzkriterien

- **AC-1** The Explorer panel has two tabs, "Files" (the file tree as before) and "Contents". The View menu has two checkable entries "Files" (Ctrl+7) and "Contents" (Ctrl+8) that select the tab. The selected tab is persisted and restored at the next start; a missing or invalid stored value selects "Files".
- **AC-2** "Contents" lists every heading H1–H6 of the open document in document order as a tree: a heading is a child of the nearest preceding heading with a lower level, and skipped levels (H1 → H3) nest under that heading. It lists exactly the headings the preview shows: ATX and setext headings, also inside lists and block quotes; not `#` lines in code blocks and not front matter lines. Each entry shows the heading as plain text: inline formatting is removed, and markup in the heading appears as text.
- **AC-3** The outline follows the document: it updates after typing (with the preview's render delay), when another document is opened and when the document is reloaded. Without an open document it shows "No document open", for a document without headings "No headings".
- **AC-4** Activating an entry (mouse click, or Enter on the keyboard) scrolls the preview so the heading is at the top of the visible area, and scrolls the source editor so the heading's line is the first visible line, with the text cursor at the start of that line. The keyboard focus stays in the outline. This is also correct for a document with front matter.
- **AC-5** Every heading in the preview carries a stable anchor `user-content-<slug>` (GitHub rules: lower case, punctuation removed, spaces become hyphens, a repeated slug gets `-1`, `-2`, …). Clicking an in-page link `[text](#slug)` in the preview scrolls the preview to that heading; a link to a missing anchor does nothing.
- **AC-6** The preview gains no new capability: the Content-Security-Policy is unchanged; the bridge gets no writable property and no method callable from the page; an anchor id consists only of letters, digits, `-` and `_`; outline entries are plain text, so a heading `<img src=x onerror=…>` is shown as text in the outline and in the preview.
- **AC-7** The outline never slows down typing: headings are collected on the render thread together with the preview, the GUI thread does no Markdown parsing, and the tree is rebuilt only when the headings changed, keeping the selected entry and the scroll position of the outline.
- **AC-8** All new user-visible strings are translatable and translated into German.

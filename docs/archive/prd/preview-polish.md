---
feature: preview-polish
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
release: 0.2.0
---

# PRD — Preview polish — front matter and typography (`preview-polish`)

## Problem

The first users of TriMark 0.1.0 found the preview coarse: the text runs to the panel edge at GitHub's 16 px, and documents with YAML front matter (common in documentation, e.g. the project's own sdd documents) start with a horizontal rule followed by a large heading made of the YAML lines, because Markdown treats the closing `---` as a setext heading underline.

## Ziel

The preview reads like a well-set document: a centred, readable column with comfortable margins and an adjustable font size, and front matter shown as an unobtrusive, collapsed block that the user can hide entirely. Decided by the owner on 2026-12-10 after trying 0.1.0.

## Nutzer

- Developers and technical writers who read and maintain Markdown documentation in project folders, on Linux, macOS and Windows.

## Umfang

- Front matter at the very start of a document is recognised and shown in the preview as a collapsed "Front matter" block with a key/value table; a preference hides it.
- Preview typography: centred content column, page margins, a smaller default base size and a preference for the preview font size.
- Both preferences in the Preferences dialog, applied immediately and persisted.
- Dark theme without a white frame (bug found by the owner in 0.1.0, added on 2026-12-10).

## Nicht-Ziele

- Fonts of the source editor, the explorer or the menus.
- Editing front matter through a form, front matter templates, TOML (`+++`) or JSON front matter.
- A YAML library: front matter is shown, not interpreted.
- Changes to the source text or the file: the source panel and saving are unaffected.

## Akzeptanzkriterien

- **AC-1** A document whose first line is exactly `---` and that has a later line `---` or `...` has YAML front matter. The preview does not render it as Markdown; instead it shows, above the content, a block "Front matter" that is collapsed by default and, when expanded, lists every top-level `key: value` line as a table row. Lines that are not simple `key: value` pairs (lists, nested maps, block scalars, comments) are shown verbatim in a monospace block below the table. A document without a closing delimiter, or with `---` not on the first line, renders exactly as before.
- **AC-2** A preference "Front matter in preview" with the choices "Collapsed" (default) and "Hidden" applies immediately to the open preview without re-rendering and is persisted. With "Hidden" no front matter is visible in the preview.
- **AC-3** The source panel always shows the full text including the front matter, and saving writes exactly the edited text: front matter handling never changes the document.
- **AC-4** The preview shows the content in a centred column of at most 860 px with page margins of 32 px left and right (16 px when the panel is narrower than 600 px) and a default base font size of 15 px; headings, code, tables and both GitHub themes keep their relative proportions.
- **AC-5** A preference "Preview font size" (12–24 px, default 15) applies immediately to the open preview without re-rendering, keeps the scroll position, and is persisted; an invalid stored value falls back to 15.
- **AC-6** The preview gains no new capability: the Content-Security-Policy is unchanged, the new bridge properties are read-only, and the front matter block is built only from escaped text (front matter containing `<script>` or `<img onerror=…>` is shown as plain text).
- **AC-7** All new user-visible strings are translatable and translated into German.
- **AC-8** In the dark theme the whole preview is dark: page background, the area around the content column and the scrollbars use the theme's colours, and no white frame or white flash appears while the page loads or the theme switches; the same holds for the light theme with light colours.

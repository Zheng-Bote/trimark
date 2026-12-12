---
feature: custom-colours
status: archived
archive-after:
touches:
  - src/core/**
  - src/extensions/**
  - src/widgets/**
  - src/ui/**
  - resources/**
  - i18n/**
  - tests/**
  - README.md
  - CHANGELOG.md
  - src/CMakeLists.txt
  - tests/CMakeLists.txt
release: 0.4.0
---

# PRD — Custom colours for preview and editor (`custom-colours`)

## Problem

TriMark offers only the two GitHub themes (light and dark). Users who read and write for long stretches want their own colours, for example black background with green text, and they want the reading view and the writing view to look different from each other. Today neither the preview nor the source editor can be coloured.

## Ziel

The user picks a background and a text colour for the preview (VIEW) and, independently, for the source editor (EDIT). Everything else in that panel (links, code, tables, selection, borders) is derived from the two colours so it stays readable. A reset per panel returns it to its default colours (the GitHub theme in the preview, the system palette in the editor). Decided by the owner on 2026-12-10 and refined on 2026-12-11 (separate pickers for VIEW and EDIT).

## Nutzer

- Developers and technical writers who read and maintain Markdown documentation in project folders, on Linux, macOS and Windows, often for hours, and who want colours that suit their eyes or their environment.

## Umfang

- A "Colours" section in the Preferences dialog with two groups, "Preview" and "Source editor", each with a background colour picker, a text colour picker and a "Reset" button.
- Derived colours per panel: links, inline code and code blocks, table and heading borders, block quotes, muted text (front matter) in the preview; selection colours in the editor.
- A contrast hint in the dialog when the chosen text and background colours are hard to read.
- Changes apply immediately to the open panels and are persisted.

## Nicht-Ziele

- Colour schemes with more than two user colours, named presets, import/export of schemes.
- Colouring the explorer, the outline, menus, toolbar, dialogs or the window frame.
- Syntax highlighting colours in the editor or in preview code blocks beyond the derived code background/text.
- Fonts (preview font size already exists; editor font is out of scope).
- Per-document or per-folder colours.

## Akzeptanzkriterien

- **AC-1** The Preferences dialog has a "Colours" section with the groups "Preview" and "Source editor"; each group has a background colour picker, a text colour picker and a "Reset" button. Each group's current state is shown (the chosen colour, or "Default" when no custom colour is set).
- **AC-2** Setting a preview background or text colour applies immediately to the open preview without re-rendering the document and keeps the scroll position; the source editor is not affected. Setting an editor colour applies immediately to the source editor and does not affect the preview.
- **AC-3** The custom colours of the preview replace the GitHub theme colours in both the light and the dark theme; the custom colours of the editor replace the system palette colours of the editor. When only one of the two colours of a panel is set, the other is that panel's default colour (current GitHub theme, or system palette).
- **AC-4** Derived preview colours (links, inline code and code block background and text, table and heading borders, block quote text, muted front matter text) are computed from the panel's background and text colour; every derived text colour has a contrast ratio of at least 4.5:1 against the background it is drawn on, and borders at least 1.5:1, for any pair of user colours whose own contrast is at least 4.5:1.
- **AC-5** In the preview the whole page uses the custom background: the area around the content column and the scrollbars (light or dark scrollbars chosen from the background's luminance), with no white frame and no flash of the theme background while loading or switching.
- **AC-6** In the source editor the background, text, selection and cursor use the custom colours or colours derived from them, with selection text readable (contrast at least 4.5:1).
- **AC-7** "Reset" of a group removes both custom colours of that panel; the panel immediately shows its default colours again (current GitHub theme, or system palette), and the reset is persisted. The other panel keeps its colours.
- **AC-8** When the chosen text and background colours of a group have a contrast ratio below 4.5:1, the dialog shows a visible hint in that group; the colours are still applied.
- **AC-9** The four colours are persisted and restored at the next start. A stored value that is not a valid opaque colour (`#RRGGBB`) is ignored and the panel falls back to its default colour.
- **AC-10** The preview gains no new capability: the Content-Security-Policy is unchanged, the colours reach the page only through a read-only bridge property, and only validated `#RRGGBB` values are passed to the page (a stored value such as `red;} body{display:none` never reaches the page).
- **AC-11** All new user-visible strings are translatable and translated into German.

---
feature: view-options
status: archived
archive-after:
touches:
  - src/core/LayoutState.hpp
  - src/core/LayoutState.cpp
  - src/core/SettingsManager.hpp
  - src/core/SettingsManager.cpp
  - src/widgets/PreviewBridge.hpp
  - src/widgets/PreviewBridge.cpp
  - src/widgets/PreviewWidget.hpp
  - src/widgets/PreviewWidget.cpp
  - src/ui/IconProvider.hpp
  - src/ui/IconProvider.cpp
  - src/ui/MainWindow.hpp
  - src/ui/MainWindow.cpp
  - src/CMakeLists.txt
  - resources/**
  - i18n/**
  - tests/**
  - docs/arc42.md
  - README.md
  - CHANGELOG.md
release: 0.6.0
---

# PRD — Explorer switch and full-width preview (`view-options`)

## Problem

"Preview only" and "Source only" hide the Explorer. To pick another file, the user has to leave the view or show all three panels. The preview limits the text to a column of 860 px, so wide tables and code blocks leave much of a large window unused. "Two Panel" does not say which panels it shows.

## Ziel

The Explorer can be added to and removed from the Preview and Source views with one switch, and the preview can use the full width of its panel.

## Nutzer

- Developers and technical writers who read and edit Markdown files in project folders, on Linux, macOS and Windows.

## Umfang

- A switch "Explorer" in the View menu and the toolbar, with a shortcut.
- A switch "Full-Width Preview" in the View menu and the toolbar, with a shortcut.
- "Two Panel" becomes "Preview+Source" (German: "Vorschau+Quelltext").

## Nicht-Ziele

- Changing the default layout, the panel order or Swap.
- Removing "Three Panel"; it stays as a direct choice (owner's decision of 2026-12-25).
- A freely adjustable text width, and zoom of the preview.

## Akzeptanzkriterien

- **AC-1** In "Preview only" and "Source only" the switch "Explorer" shows and hides the Explorer next to the panel. Each of the two views remembers its own choice when the user changes the view. By default both are without the Explorer, as before.
- **AC-2** In "Preview+Source" switching the Explorer on changes to "Three Panel"; in "Three Panel" switching it off changes to "Preview+Source". In "Explorer only" the switch is on and disabled.
- **AC-3** The choices of AC-1 are restored on the next start; missing or invalid stored values mean "without Explorer". "Reset Layout" clears both.
- **AC-4** Showing and hiding the Explorer recreates no panel and keeps the document, unsaved text and the sizes of the panels.
- **AC-5** The switch "Full-Width Preview" lets the text use the full width of the preview panel; switched off, the text column is limited to 860 px as before. It applies in every view that shows the preview, is disabled in the others, keeps the relative scroll position, and is restored on the next start (default: off).
- **AC-6** The action "Two Panel" is named "Preview+Source" (German "Vorschau+Quelltext"); the new switches are translated, have an icon that follows the theme, and a shortcut.

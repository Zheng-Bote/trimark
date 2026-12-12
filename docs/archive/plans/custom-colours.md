---
feature: custom-colours
status: archived
archive-after:
release: 0.4.0
---

# Plan — Custom colours for preview and editor (`custom-colours`)

Reihenfolge der Umsetzung. Jede Task nennt das Akzeptanzkriterium, auf das sie einzahlt.

One issue, one branch `feat/custom-colours`, one pull request. The PR builds with `-DTRIMARK_WARNINGS_AS_ERRORS=ON`, passes `ctest` and `sdd gate pre-merge`, updates CHANGELOG, and is reviewed by Agy before the human merges. README and user documentation are written by Agy.

## Tasks

- [x] AC-4 AC-6 AC-9 `core/ColourScheme` (parse, contrast, mix, ensureContrast, derive, defaults); `tst_colourscheme` with the colour grid.
- [x] AC-9 `SettingsManager::customColours` / `setCustomColours`; `tst_settingsmanager`.
- [x] AC-2 AC-3 AC-5 AC-10 Bridge property `colours`, `PreviewWidget::setCustomColours`, `preview.js`, `preview.css`; `tst_previewwidget`.
- [x] AC-2 AC-3 AC-6 AC-7 `SourceEditorWidget::setCustomColours` with the inherited default palette; `tst_sourceeditorwidget`.
- [x] AC-1 AC-7 AC-8 Preferences "Colours" group, wiring and start-up values in `MainWindow`/`Application`; `tst_preferencesdialog`, `tst_mainwindow`.
- [x] AC-11 German translations; CHANGELOG.
- [x] AC-3 AC-4 AC-5 AC-7 AC-10 Review fixes (architect round 1, Agy round 1): 8-bit quantisation in `ensureContrast`, theme-owned element colours and `color-scheme` in `preview.css`, editor default from the inherited palette via `changeEvent`, tests for dark theme with light custom colours and an isolated invalid `scheme`.

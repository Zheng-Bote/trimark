---
feature: custom-colours
status: active
archive-after:
---

# Plan — Custom colours for preview and editor (`custom-colours`)

Reihenfolge der Umsetzung. Jede Task nennt das Akzeptanzkriterium, auf das sie einzahlt.

One issue, one branch `feat/custom-colours`, one pull request. The PR builds with `-DTRIMARK_WARNINGS_AS_ERRORS=ON`, passes `ctest` and `sdd gate pre-merge`, updates CHANGELOG, and is reviewed by Agy before the human merges. README and user documentation are written by Agy.

## Tasks

- [ ] AC-4 AC-6 AC-9 `core/ColourScheme` (parse, contrast, mix, ensureContrast, derive, defaults); `tst_colourscheme` with the colour grid.
- [ ] AC-9 `SettingsManager::customColours` / `setCustomColours`; `tst_settingsmanager`.
- [ ] AC-2 AC-3 AC-5 AC-10 Bridge property `colours`, `PreviewWidget::setCustomColours`, `preview.js`, `preview.css`; `tst_previewwidget`.
- [ ] AC-2 AC-3 AC-6 AC-7 `SourceEditorWidget::setCustomColours` with captured default palette; `tst_sourceeditorwidget`.
- [ ] AC-1 AC-7 AC-8 Preferences "Colours" group, wiring and start-up values in `MainWindow`/`Application`; `tst_preferencesdialog`, `tst_mainwindow`.
- [ ] AC-11 German translations; CHANGELOG.

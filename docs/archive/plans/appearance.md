---
feature: appearance
status: archived
archive-after:
release: 0.4.0
---

# Plan — App-wide theme and editor font size (`appearance`)

Reihenfolge der Umsetzung. Jede Task nennt das Akzeptanzkriterium, auf das sie einzahlt.

One issue, one branch `feat/appearance`, one pull request. The PR builds with `-DTRIMARK_WARNINGS_AS_ERRORS=ON`, passes `ctest` and `sdd gate pre-merge`, updates CHANGELOG, and is reviewed by Agy before the human merges. README and architecture documentation are written by Agy.

## Tasks

- [x] AC-1 AC-2 `ui/ApplicationAppearance` (`applyColourScheme`, `fallbackPalette`); `tst_applicationappearance`.
- [x] AC-1 AC-3 AC-4 Wiring in `MainWindow` at start and on preference change, icon re-tinting; `tst_mainwindow`.
- [x] AC-5 `SourceEditorWidget::setFontSize`, `SettingsManager::editorFontSize`, Preferences spin box, wiring; tests.
- [x] AC-6 German translations; CHANGELOG.
- [x] AC-1 AC-2 AC-4 AC-5 Review fixes (Agy round 1): fallback removed when the request is honoured, stored-palette property and all roles, re-apply on `colorSchemeChanged`, editor defaults to the open dialog on theme change, effective point size and clamping, start-path and toolbar-icon tests.

---
feature: mvp-reader-3-layout
status: archived
archive-after:
release: 0.1.0
---

# Plan — MVP 3 — layout, menus, toolbar and settings (`mvp-reader-3-layout`)

Reihenfolge der Umsetzung. Jede Task nennt das Akzeptanzkriterium, auf das sie einzahlt.

One issue, one branch `feat/mvp-reader-3-layout`, one pull request. The PR builds with `-DTRIMARK_WARNINGS_AS_ERRORS=ON`, passes `ctest` and `sdd gate pre-merge`, updates README and CHANGELOG, and is reviewed by Agy before the human merges.

## Tasks

- [x] AC-1 AC-2 `LayoutState` (per-panel sizes), `LayoutManager`, Swap, Reset Layout.
- [x] AC-4 AC-8 Menus, shortcuts with platform fallbacks, `AboutDialog`, confirmation before discarding unsaved changes.
- [x] AC-5 `IconProvider` (`QIconEngine`) and own SVG icons.
- [x] AC-3 AC-7 `SettingsManager`, `PreferencesDialog`.
- [x] AC-6 Extension commands in the "Extensions" menu; test extension.

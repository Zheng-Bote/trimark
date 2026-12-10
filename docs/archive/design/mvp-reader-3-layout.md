---
feature: mvp-reader-3-layout
status: archived
archive-after:
touches: ["src/ui/**", "src/app/**", "src/core/**", "src/widgets/**", "resources/**", "tests/**", "i18n/**", "cmake/**", "CMakeLists.txt", "src/CMakeLists.txt", "README.md", "CHANGELOG.md"]
release: 0.1.0
---

# Tech Spec — MVP 3 — layout, menus, toolbar and settings (`mvp-reader-3-layout`)

Setzt das PRD `docs/prd/mvp-reader-3-layout.md` um. Die Verfassung hat Vorrang; diese Tech Spec darf sie präzisieren, nie lockern.

## Architektur

This feature implements the following sections of the shared architecture `docs/notes/mvp-reader-architecture.md`; they are binding for this feature as part of this Tech Spec: "Layout management", "Menus, settings and dialogs", "Schnittstellen" (shortcut table, icons, `QApplication`), "Datenmodell" (enums, settings keys), "Extension interfaces" (commands), "Testing conventions".

## Schnittstellen

As specified in the sections named above; no further interfaces.

## Datenmodell

As specified in "Datenmodell" of `docs/notes/mvp-reader-architecture.md`, as far as the sections above use it.

## Umsetzung der Akzeptanzkriterien

| AC | Umsetzung | Test |
|---|---|---|
| AC-1 | `LayoutState`, `LayoutManager`, actions | `tst_layoutstate`, `tst_layoutmanager` |
| AC-2 | `LayoutState::swapPreviewSource`, `LayoutManager`, `PreferencesDialog` | `tst_layoutstate`, `tst_layoutmanager` |
| AC-3 | `SettingsManager` | `tst_settingsmanager` |
| AC-4 | `MainWindow` menus/shortcuts, `AboutDialog` | `tst_mainwindow` |
| AC-5 | `IconProvider` (`QIconEngine`) | `tst_iconprovider` |
| AC-6 | `MainWindow` extension menu | `tst_mainwindow` |
| AC-7 | `PreferencesDialog`, `SettingsManager` | `tst_preferencesdialog` |
| AC-8 | `MainWindow` (Reload, `closeEvent`) | `tst_mainwindow` |

Each test function carries `// mvp-reader-3-layout AC-<n>: …` in the line directly above it.

## Sicherheit

No new preview capability. Settings contain no secrets (Security rule 3). Strict rule 8 (no data loss): Reload, Exit and closing the window confirm before discarding unsaved changes; tests use their own settings file, never the user's. Icons are bundled; no external icon packs.

## Offene Punkte

- None.

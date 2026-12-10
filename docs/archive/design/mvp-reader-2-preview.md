---
feature: mvp-reader-2-preview
status: archived
archive-after:
touches: ["CMakeLists.txt", "src/CMakeLists.txt", "src/main.cpp", "src/app/**", "src/widgets/**", "src/ui/**", "src/core/**", "src/extensions/**", "resources/**", "tests/**", "i18n/**", "cmake/**", "README.md", "CHANGELOG.md"]
release: 0.1.0
---

# Tech Spec — MVP 2 — panels and live preview (`mvp-reader-2-preview`)

Setzt das PRD `docs/prd/mvp-reader-2-preview.md` um. Die Verfassung hat Vorrang; diese Tech Spec darf sie präzisieren, nie lockern.

## Architektur

This feature implements the following sections of the shared architecture `docs/notes/mvp-reader-architecture.md`; they are binding for this feature as part of this Tech Spec: "Architektur" (targets `trimark_widgets`, `trimark_ui`, `trimark_app`, `TriMark`), "Source tree" (`src/widgets/**`, `src/ui/**`, `src/app/**`, `src/extensions/**`, `resources/**`), "Rendering flow" steps 4–5, "Preview security" (scheme, CSP, profile, settings, navigation, bridge), "Explorer and drag & drop" (filter proxy and explorer activation; drops belong to `mvp-reader-4-persistence`), "Schnittstellen" (signals, JS bridge), "Testing conventions".

## Schnittstellen

As specified in the sections named above; no further interfaces.

## Datenmodell

As specified in "Datenmodell" of `docs/notes/mvp-reader-architecture.md`, as far as the sections above use it.

## Umsetzung der Akzeptanzkriterien

| AC | Umsetzung | Test |
|---|---|---|
| AC-1 | `ExplorerWidget`, `MarkdownFileFilterProxy` | `tst_markdownfilefilterproxy` |
| AC-2 | `MainWindow` wiring, `Application` | `tst_mainwindow` |
| AC-3 | `SourceEditorWidget`, `preview.js` | `tst_sourceeditorwidget`, `tst_previewwidget` |
| AC-4 | `PreviewWidget`, `shell.html`, `PreviewSchemeHandler` | `tst_previewwidget`, `tst_previewschemehandler` |
| AC-5 | `PreviewSchemeHandler` | `tst_previewschemehandler` |
| AC-6 | `PreviewPage` (`acceptNavigationRequest`, `newWindowRequested`, `createWindow`) | `tst_previewpage` |
| AC-7 | `ThemeManager`, `GithubThemeAssets`, `PreviewBridge::stylesChanged` | `tst_thememanager`, `tst_previewwidget` |

Each test function carries `// mvp-reader-2-preview AC-<n>: …` in the line directly above it.

## Sicherheit

Security rules 1 and 2: CSP, host-syntax scheme with path allowlist, `ResourcePolicy` re-check in the scheme handler, per-widget off-the-record profile, hardened `QWebEngineSettings`, one-time shell load, `newWindowRequested` routed through `LinkPolicy`. Security rule 4: `github-markdown-css` (MIT) bundled with its notice in `THIRD_PARTY_NOTICES.md`.

## Offene Punkte

- None.

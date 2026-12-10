---
feature: mvp-reader-2-preview
status: active
archive-after:
---

# Plan — MVP 2 — panels and live preview (`mvp-reader-2-preview`)

Reihenfolge der Umsetzung. Jede Task nennt das Akzeptanzkriterium, auf das sie einzahlt.

One issue, one branch `feat/mvp-reader-2-preview`, one pull request. The PR builds with `-DTRIMARK_WARNINGS_AS_ERRORS=ON`, passes `ctest` and `sdd gate pre-merge`, updates README and CHANGELOG, and is reviewed by Agy before the human merges.

## Tasks

- [ ] AC-1 `ExplorerWidget` + `MarkdownFileFilterProxy`.
- [ ] AC-3 `SourceEditorWidget` (user edits only emit `textEdited`).
- [ ] AC-4 AC-5 AC-6 `PreviewWidget`, `PreviewPage`, `PreviewSchemeHandler`, `PreviewBridge`, `shell.html`, `preview.js`, scheme registration.
- [ ] AC-7 `ThemeManager`, `GithubThemeAssets`, third-party notices.
- [ ] AC-2 Minimal `MainWindow` + `Application` wiring.

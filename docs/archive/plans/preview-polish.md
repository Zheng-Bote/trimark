---
feature: preview-polish
status: archived
archive-after:
release: 0.2.0
---

# Plan — Preview polish — front matter and typography (`preview-polish`)

Reihenfolge der Umsetzung. Jede Task nennt das Akzeptanzkriterium, auf das sie einzahlt.

One issue, one branch `feat/preview-polish`, one pull request. The PR builds with `-DTRIMARK_WARNINGS_AS_ERRORS=ON`, passes `ctest` and `sdd gate pre-merge`, updates README and CHANGELOG, and is reviewed by Agy before the human merges.

## Tasks

- [x] AC-1 AC-3 AC-6 `FrontmatterExtension` (split, strip, escaped block), registered in `Application`; `tst_frontmatter`.
- [x] AC-4 `preview.css`, linked in `shell.html`.
- [x] AC-2 AC-5 Bridge properties `fontSize` and `showFrontmatter`, `preview.js`, `PreviewWidget` setters.
- [x] AC-2 AC-5 Settings keys, Preferences "Preview" group, wiring in `MainWindow`/`Application`.
- [x] AC-8 Page stylesheets per theme in `GithubThemeAssets`, page background colour in `PreviewWidget`.
- [x] AC-7 German translations; README and CHANGELOG.

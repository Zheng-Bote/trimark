---
feature: preview-polish
status: active
archive-after:
---

# Plan — Preview polish — front matter and typography (`preview-polish`)

Reihenfolge der Umsetzung. Jede Task nennt das Akzeptanzkriterium, auf das sie einzahlt.

One issue, one branch `feat/preview-polish`, one pull request. The PR builds with `-DTRIMARK_WARNINGS_AS_ERRORS=ON`, passes `ctest` and `sdd gate pre-merge`, updates README and CHANGELOG, and is reviewed by Agy before the human merges.

## Tasks

- [ ] AC-1 AC-3 AC-6 `FrontmatterExtension` (split, strip, escaped block), registered in `Application`; `tst_frontmatter`.
- [ ] AC-4 `preview.css`, linked in `shell.html`.
- [ ] AC-2 AC-5 Bridge properties `fontSize` and `showFrontmatter`, `preview.js`, `PreviewWidget` setters.
- [ ] AC-2 AC-5 Settings keys, Preferences "Preview" group, wiring in `MainWindow`/`Application`.
- [ ] AC-7 German translations; README and CHANGELOG.

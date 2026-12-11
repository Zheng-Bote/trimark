---
feature: document-outline
status: archived
archive-after:
release: 0.2.0
---

# Plan — Document outline — Files and Contents tabs (`document-outline`)

Reihenfolge der Umsetzung. Jede Task nennt das Akzeptanzkriterium, auf das sie einzahlt.

One issue, one branch `feat/document-outline`, one pull request. The PR builds with `-DTRIMARK_WARNINGS_AS_ERRORS=ON`, passes `ctest` and `sdd gate pre-merge`, updates README and CHANGELOG, and is reviewed by Agy before the human merges.

## Tasks

- [x] AC-2 AC-5 AC-6 AC-7 `Outline.hpp`, `headingSlug`, heading walk and anchors in `MarkdownRenderer`, `RenderResult::outline`; `tst_outline`.
- [x] AC-4 Line-preserving front matter pre-processor (amendment); `tst_frontmatter`, pipeline line numbers.
- [x] AC-4 AC-5 AC-6 Bridge property, `PreviewWidget::scrollToAnchor`, in-page links in `PreviewPage`, `preview.js`; `tst_previewwidget`, `tst_previewpage`.
- [x] AC-4 `SourceEditorWidget::revealLine`.
- [x] AC-2 AC-3 AC-7 `OutlineWidget`, `SidePanelWidget`; `tst_outlinewidget`.
- [x] AC-1 AC-3 AC-4 Settings key, View actions, wiring in `MainWindow`; `tst_mainwindow`, `tst_settingsmanager`.
- [x] AC-8 German translations; README and CHANGELOG.

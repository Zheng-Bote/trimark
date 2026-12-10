---
feature: document-outline
status: active
archive-after:
touches:
  - src/core/**
  - src/extensions/**
  - src/widgets/**
  - src/ui/**
  - src/app/**
  - resources/**
  - i18n/**
  - tests/**
  - README.md
  - CHANGELOG.md
  - src/CMakeLists.txt
  - tests/CMakeLists.txt
  - docs/design/preview-polish.md
---

# Tech Spec — Document outline — Files and Contents tabs (`document-outline`)

Setzt das PRD `docs/prd/document-outline.md` um. Die Verfassung hat Vorrang; diese Tech Spec darf sie präzisieren, nie lockern.

## Architektur

Builds on the shared design `docs/notes/mvp-reader-architecture.md` (sections "Preview", "Extension interfaces", "Menus, settings and dialogs", "Testing conventions") and on `docs/design/preview-polish.md`, which stay binding except where this spec amends them (marked **Amendment**).

**Headings come from the render pipeline, not from a second parser.** The outline must list exactly the headings the preview shows (AC-2), and its line numbers must point into the source (AC-4). `MarkdownRenderer` already holds the cmark-gfm AST; it collects the headings and inserts their anchors in the same pass, on the render pool (constitution Architektur 4, AC-7).

- `src/core/Outline.hpp`: `struct OutlineEntry { int level; QString text; QString anchor; int line; bool operator==(const OutlineEntry&) const = default; }` and `using Outline = QList<OutlineEntry>;`. `line` is 1-based in the document text; `anchor` is the full id (`user-content-<slug>`).
- `RenderResult` gets `Outline outline` (part of the defaulted `operator==`).
- `MarkdownRenderer::render` returns the HTML and the outline (new return struct `RenderedMarkdown { QString html; Outline outline; }`; the pipeline copies both into `RenderResult`). After parsing and `LocalUrlRewriter::rewrite`, one AST walk (`cmark_iter`) over all `CMARK_NODE_HEADING` nodes:
  - `level` = `cmark_node_get_heading_level`, `line` = `cmark_node_get_start_line` (for setext headings the text line, as cmark reports it).
  - `text` = concatenated literals of descendant `TEXT` and `CODE` nodes; `SOFTBREAK`/`LINEBREAK` become a space; whitespace simplified. Inline HTML nodes contribute their literal as text (raw HTML is omitted in the preview, but the outline shows what the author wrote, as plain text).
  - The slug is computed from `text` (rules below), de-duplicated across the document, and the anchor is inserted as the **first child** of the heading: a `CMARK_NODE_CUSTOM_INLINE` node whose `on_enter` is `<a id="user-content-<slug>" class="trimark-anchor" aria-hidden="true"></a>` and `on_exit` empty. cmark-gfm renders custom inline literals verbatim regardless of `CMARK_OPT_UNSAFE`, so raw HTML stays omitted for document content. No string search in the HTML.
- **Slug rules (AC-5, AC-6), a pure function `core::headingSlug(QStringView text)`:** lower-case (`QString::toLower`); keep letters and digits (`QChar::isLetterOrNumber`, so non-ASCII letters such as `ä` stay), `-` and `_`; a space becomes `-`; every other character is dropped. Duplicates: the first occurrence keeps the slug, later ones get `-1`, `-2`, … (GitHub behaviour). An empty slug becomes `heading` (then `heading-1`, …). Because only letters, digits, `-` and `_` remain, the id needs no escaping; the function asserts this in tests, not at runtime. The prefix `user-content-` keeps document ids from clobbering ids or globals of the page (`#content`, `window.*`).

**Amendment — pre-processors keep line numbers.** Source line numbers are only correct if pre-processors do not add or remove lines before content. New contract for `IMarkdownPreprocessor` (to be added to "Extension interfaces" of the shared design by the architect after the merge): *a pre-processor keeps every line of the input in place; content it removes is replaced by the same number of empty lines.* `FrontmatterExtension::Preprocessor` changes accordingly: instead of `markdown.sliced(bodyStart)` it returns as many `\n` as the block has lines (delimiters included) followed by the body. Leading empty lines do not change cmark's output, so preview-polish AC-1 still holds; this spec amends `docs/design/preview-polish.md` line "returns the markdown with the block removed" in the same PR (the architect's edit, committed with the docs).

**Preview scrolling (AC-4, AC-5, AC-6).**

- `PreviewBridge` gets a **signal** `scrollToAnchorRequested(const QString& anchorId)` — no property, no slot, no `Q_INVOKABLE`. QWebChannel exposes signals to the page as notifications only.
- `PreviewWidget::scrollToAnchor(const QString& anchorId)` emits it (after `ensureBridge()`).
- `preview.js` connects: `const el = document.getElementById(id); if (el) el.scrollIntoView({block: 'start'});` — `getElementById` only, never a selector built from the id. The anchor element sits inside the heading, so the heading's top aligns with the viewport top (within the heading's margin).
- In-page links: `PreviewPage::routeLink` gets a new signal `inPageLinkRequested(const QString& fragment)` for `LinkPolicy::Kind::InPage` (fragment percent-decoded). `PreviewWidget` maps it to `scrollToAnchor("user-content-" + fragment)`; `preview.js` falls back to the lower-cased id if the exact one does not exist (`[x](#Setup)`). A missing anchor does nothing. The page still never navigates.

**Source editor (AC-4).** `SourceEditorWidget::revealLine(int line)`: clamps `line` to the document, places the cursor at the start of that block (`QTextCursor`, no selection), and scrolls so the block is the first visible line (`verticalScrollBar()->setValue(block.firstLineNumber())` for `QPlainTextEdit`, whose scroll unit is lines). It does not call `setFocus`.

**Explorer panel (AC-1, AC-3).**

- `widgets::OutlineWidget` (`src/widgets/OutlineWidget.{hpp,cpp}`): a `QTreeWidget` (one column, header hidden, uniform row heights) plus a placeholder `QLabel` in a `QStackedLayout`.
  - `void setOutline(const core::Outline&)`: if equal to the current outline, nothing happens. Otherwise it rebuilds the tree with a stack of open parents (a heading becomes the child of the nearest preceding entry with a lower level), expands all items, sets each item's text with `setText` (plain text), restores the selection to the entry with the same anchor if one exists, and restores the vertical scroll value (AC-7).
  - `void showNoDocument()`: clears and shows "No document open"; an empty outline shows "No headings".
  - Signal `headingActivated(const core::OutlineEntry&)` on `itemClicked` and on `itemActivated` (Enter); an activation emits once per user action.
- `widgets::SidePanelWidget` (`src/widgets/SidePanelWidget.{hpp,cpp}`): a `QTabWidget` with the existing `ExplorerWidget` ("Files") and the `OutlineWidget` ("Contents"); `setCurrentTab(SidePanelTab)`, signal `currentTabChanged(SidePanelTab)`. It replaces `explorer_` in the `LayoutManager` panel array, so layout modes, order and sizes are unchanged (the panel is still the "Explorer" panel).
- `core::SidePanelTab { Files, Contents }` in `src/core/SettingsManager.hpp`; settings key `explorer/tab` with values `files` | `contents`, default and fallback `files`.
- `MainWindow`:
  - View menu, after "Reset Layout" with a separator: checkable actions `actionShowFiles` "&Files" (Ctrl+7) and `actionShowContents` "&Contents" (Ctrl+8) in an exclusive `QActionGroup`, kept in sync with the tab. They select the tab and persist it; if the Explorer panel is hidden in the current layout, the layout is not changed (the tab is shown the next time the panel is visible).
  - On `RenderScheduler::rendered` for the current document: `outline_->setOutline(result.outline)` next to `previewWidget_->setContent`. On close of the folder or when no document is open: `showNoDocument()`. A pending load (invariant 11) keeps the old outline until the new document renders.
  - `headingActivated(entry)` → `previewWidget_->scrollToAnchor(entry.anchor)` and `sourceEditor_->revealLine(entry.line)`. If the outline is older than the editor text (render pending), the line may no longer be the heading; it is clamped and the next render corrects the outline. No extra render is forced.

**Layering.** `core` gains `Outline.hpp` and slug logic (no widgets); `widgets` gains the two widgets; `ui` wires them. No new dependency, no extension interface signature change.

## Datenmodell

- `RenderResult.outline` (render pool → GUI thread, copied with the signal).
- Settings: `explorer/tab` (`files`|`contents`).
- No change to documents or files.

## Schnittstellen

- `core::OutlineEntry`, `core::Outline`, `core::headingSlug`, `core::RenderResult::outline`.
- `PreviewBridge::scrollToAnchorRequested(QString)` (signal only), `PreviewPage::inPageLinkRequested(QString)`, `PreviewWidget::scrollToAnchor(QString)`.
- `SourceEditorWidget::revealLine(int)`.
- `OutlineWidget`, `SidePanelWidget`, `SettingsManager::sidePanelTab()/setSidePanelTab()`.

## Risiken

- **Stale outline while typing:** an activation between a keystroke and the next render uses the previous line number; acceptable, corrected by the next render (300 ms default).
- **Third-party pre-processors** could break line numbers if they ignore the new contract; the only pre-processor today is built in and tested.
- **Slug compatibility:** GitHub's exact rules for some symbols (emoji, punctuation inside words) may differ in edge cases; links written for GitHub work for the common cases covered by tests.

## Teststrategie

| AC | Mechanism | Tests |
|---|---|---|
| AC-1 | `SidePanelWidget`, actions, `explorer/tab` | `tst_mainwindow` (tabs, actions Ctrl+7/Ctrl+8 checked state, persisted and restored, layout unchanged when the panel is hidden), `tst_settingsmanager` (round trip, invalid → files) |
| AC-2 | AST walk in `MarkdownRenderer`, `OutlineWidget` tree | `tst_outline` (levels, setext, headings in lists and block quotes, `#` in fenced and indented code, inline code/emphasis/link text, inline HTML as text, front matter document lists no YAML), `tst_outlinewidget` (nesting incl. skipped levels and a leading H3) |
| AC-3 | `rendered` → `setOutline`, placeholders | `tst_mainwindow` (typing a new heading appears via `QTRY`, switching documents, reload, no document), `tst_outlinewidget` (placeholders) |
| AC-4 | `scrollToAnchor`, `revealLine` | `tst_previewwidget` (heading top ≈ viewport top after `scrollToAnchor`, unknown anchor keeps `scrollY`), `tst_sourceeditor` or `tst_mainwindow` (first visible block and cursor position, focus unchanged), `tst_mainwindow` (click and Enter in the outline move both; correct line with front matter) |
| AC-5 | slug rules, custom inline anchor, in-page links | `tst_outline` (slugs: case, punctuation, spaces, umlauts, duplicates, empty → `heading`, id in HTML), `tst_previewpage` (in-page link emits fragment, never navigates), `tst_previewwidget` (clicking `#slug` link scrolls; exact and lower-case fallback; missing anchor no-op) |
| AC-6 | signal-only bridge, `getElementById`, plain text | `tst_previewwidget` (CSP line unchanged; `QMetaObject` of the bridge: no new writable property, no invokable method; `scrollToAnchorRequested` is a signal), `tst_outline` (ids only `[\p{L}\p{N}_-]`; `<img onerror>` heading escaped in HTML and plain in the outline), `tst_outlinewidget` (item text equals the raw string) |
| AC-7 | render-thread extraction, rebuild on change | `tst_outlinewidget` (equal outline → no rebuild, selection and scroll value kept; changed outline keeps the selection by anchor), `tst_outline` (pipeline result carries the outline) |
| AC-8 | `tr()` | `tst_translations` |

Pipeline and front matter: `tst_frontmatter` checks that the pre-processor keeps the line count (body lines keep their numbers) and that the rendered HTML is unchanged; a pipeline test checks outline line numbers after front matter.

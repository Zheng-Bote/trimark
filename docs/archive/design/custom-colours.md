---
feature: custom-colours
status: archived
archive-after:
touches:
  - src/core/**
  - src/extensions/**
  - src/widgets/**
  - src/ui/**
  - resources/**
  - i18n/**
  - tests/**
  - README.md
  - CHANGELOG.md
  - src/CMakeLists.txt
  - tests/CMakeLists.txt
release: 0.4.0
---

# Tech Spec — Custom colours for preview and editor (`custom-colours`)

Setzt das PRD `docs/prd/custom-colours.md` um. Die Verfassung hat Vorrang; diese Tech Spec darf sie präzisieren, nie lockern.

## Architektur

Builds on the shared design `docs/notes/mvp-reader-architecture.md` and on the archived `preview-polish` spec (`docs/archive/design/preview-polish.md`), whose rule stays: **presentation goes through the bridge, not the render pipeline**, so a colour change never re-renders the document. No extension interface changes, no new dependency, no new preview capability, hence no ADR.

**Colour logic lives in `core`, pure and unit-tested.** New `src/core/ColourScheme.{hpp,cpp}` (QtGui `QColor` only; `core` already links `Qt6::Gui`):

- `struct CustomColours { std::optional<QColor> background; std::optional<QColor> text; }` — the user's choice for one panel; `isEmpty()` when both are unset.
- `enum class ColourTarget { Preview, Editor }`.
- `std::optional<QColor> parseHexColour(QStringView)` — accepts exactly `#RRGGBB` (case-insensitive), opaque; everything else is `std::nullopt`. `QString toHex(const QColor&)` always yields lower-case `#rrggbb` from `QColor::name(QColor::HexRgb)`.
- `double contrastRatio(const QColor&, const QColor&)` — WCAG 2.x relative luminance, range 1–21. `bool isDark(const QColor&)` — relative luminance < 0.18.
- `QColor ensureContrast(QColor candidate, const QColor& against, double minimum)` — moves `candidate` in HSL lightness away from `against` (towards white on dark, towards black on light backgrounds) in small steps until `minimum` is reached; if it cannot be reached, returns black or white, whichever contrasts more. Every candidate is quantised to 8-bit RGB before it is measured (and the early return checks the quantised input), because the palette reaches the page and the editor as 8-bit `#rrggbb`: the guarantee holds for the colours actually drawn, not for higher-precision intermediates.
- `PreviewPalette derivePreviewPalette(QColor background, QColor text)` with the fields `background, text, link, codeBackground, codeText, border, muted, scheme` (`scheme` = `"dark"` or `"light"` from `isDark(background)`):
  - `link`: GitHub's accent hue (`#0969da` on light, `#4493f8` on dark backgrounds) passed through `ensureContrast(…, background, 4.5)`. Links are additionally underlined in custom mode, so they stay distinguishable even when the accent ends up close to the text colour.
  - `codeBackground`: `mix(background, text, 0.08)`; `codeText`: `ensureContrast(text, codeBackground, 4.5)`.
  - `border`: `ensureContrast(mix(background, text, 0.25), background, 1.5)`.
  - `muted` (block quotes, front matter): `ensureContrast(mix(text, background, 0.35), background, 4.5)`.
- `EditorPalette deriveEditorPalette(QColor background, QColor text)` with `background, text, selectionBackground, selectionText`: `selectionBackground = mix(background, text, 0.30)`, `selectionText = ensureContrast(text, selectionBackground, 4.5)`.
- `mix(a, b, t)` is linear in sRGB, exposed for tests.

The guarantees of PRD AC-4 and AC-6 are properties of these functions and are tested over a grid of colour pairs (all pairs from a fixed set of ~20 colours, including black/green, white/black, mid greys, saturated hues) whose own contrast is ≥ 4.5; the grid checks the contrast after a `toHex` / `parseHexColour` round trip.

**Defaults for a partially set panel (AC-3).** The preview defaults come from the current theme: light `#ffffff` / `#1f2328`, dark `#0d1117` / `#f0f6fc` (github-markdown-css canvas and fg colours), as a `core` function `PreviewPalette defaultPreviewColours(Theme)`. The editor defaults are the `QPalette::Base` / `QPalette::Text` the editor would inherit without custom colours (`QApplication::palette(editor)`), derived anew each time rather than captured once, so they follow a system light/dark switch.

**Preview.** `PreviewWidget::setCustomColours(core::CustomColours)` stores the choice; `applyTheme` and `setCustomColours` both recompute: if the choice is empty, the bridge property is cleared and `QWebEnginePage::setBackgroundColor` gets the theme canvas colour as today; otherwise the missing colour is taken from the theme default, `derivePreviewPalette` runs, the page background colour is set to the custom background (no flash, AC-5) and the palette is published.

- `PreviewBridge` gains `Q_PROPERTY(QVariantMap colours READ colours NOTIFY coloursChanged)`, read-only like `fontSize`. Keys: `background, text, link, codeBackground, codeText, border, muted` (each a `#rrggbb` string produced by `toHex`, never user text) and `scheme` (`light`|`dark`). An empty map means "theme colours". Re-applied when the bridge is recreated (bridge invariant).
- `preview.js` on connect and on `coloursChanged`: if the map is empty, removes the class `trimark-custom-colours` from `document.documentElement` and the `--trimark-c-*` properties; otherwise checks each value again against `/^#[0-9a-f]{6}$/` and `scheme` against `light|dark` (defence in depth; an invalid map is treated as empty), sets `--trimark-c-background`, `--trimark-c-text`, `--trimark-c-link`, `--trimark-c-code-bg`, `--trimark-c-code-text`, `--trimark-c-border`, `--trimark-c-muted`, `--trimark-c-scheme` through CSSOM `style.setProperty` (allowed by the CSP, as for `--trimark-font-size`) and adds the class. The scroll position is untouched because no content is replaced.
- `preview.css` gains a block scoped to `html.trimark-custom-colours`, with id specificity (`#content.markdown-body …`) so it wins over the later-appended github-markdown-css: `:root` `color-scheme` and `background-color`; `#content.markdown-body` `color`/`background-color`; `a` colour plus `text-decoration: underline`; `code`, `tt`, `pre`, `.highlight pre` background and colour; `table th, table td, table tr, hr, h1`–`h6`, `blockquote` border colours (`hr` background); `blockquote` text colour; and it redefines `--trimark-fg-muted` / `--trimark-border-muted` so the front matter block follows. github-markdown-css also sets colours on elements itself, so the block overrides them too: `#content.markdown-body` `color-scheme` (scrollbars and form controls inside the content); `table tr` background (custom background) and `table tr:nth-child(2n)` background and text (`codeBackground` / `codeText`); `h6` and `.footnotes` text (`muted`), `.footnotes` top border and `.footnotes li:target` text; `kbd` background, text, border and inset shadow; `mark` background and text (`codeBackground` / `codeText`); `::placeholder` (`muted`). The `.pl-*` syntax-highlighting classes stay out of scope (PRD Nicht-Ziele). Without the class nothing changes, so both GitHub themes stay exactly as in 0.2.0.
- The CSP meta in `shell.html` is unchanged (AC-10).

**Editor.** `SourceEditorWidget::setCustomColours(core::CustomColours)`: with an empty choice it calls `setPalette(QPalette())` on the `QPlainTextEdit`, so the editor inherits again and keeps following the system; otherwise it fills the missing colour from the inherited default (see above), runs `deriveEditorPalette` and sets `QPalette::Base`, `Text`, `Highlight`, `HighlightedText` (Active and Inactive groups) on the `QPlainTextEdit`. The text cursor is drawn in `QPalette::Text`, so it follows the text colour (AC-6). A system switch reaches `SourceEditorWidget` (the wrapper has no explicit palette) as `QEvent::PaletteChange` in its own `changeEvent`, where active custom colours are re-applied once, so a partial choice picks up the new default; no application-wide event filter. A palette set only for the class `QPlainTextEdit` (`QApplication::setPalette(pal, "QPlainTextEdit")`) without a change of the global palette is out of scope.

**Settings.** `SettingsManager`: `core::CustomColours customColours(core::ColourTarget) const` and `void setCustomColours(core::ColourTarget, const core::CustomColours&)`. An unset colour removes its key; a stored value is parsed with `parseHexColour`, anything invalid counts as unset (AC-9).

**Preferences.** `PreferencesDialog` gets a "Colours" group with two sub-groups "Preview" and "Source editor". Each has "Background:" and "Text:" buttons showing a swatch and the hex value, or "Default" when unset; clicking opens `QColorDialog::getColor` (no alpha channel) with the current effective colour; a "Reset" button; and a hint label "Text and background are hard to read (contrast below 4.5:1)." that is visible only when both effective colours are known and `contrastRatio < 4.5` (AC-8). The dialog needs the defaults to judge a partially set pair: it receives them per target (`setDefaultColours(ColourTarget, QColor background, QColor text)`). Signal `customColoursChanged(trimark::core::ColourTarget, trimark::core::CustomColours)`; `MainWindow` persists it and forwards it to `PreviewWidget` or `SourceEditorWidget`, and passes the stored values at start. `setCustomColours(ColourTarget, CustomColours)` on the dialog exists for tests and for the initial state; the colour dialog itself is not driven by tests. `MainWindow` passes the current defaults when the dialog opens and again when the theme preference changes; an open dialog does not follow a system palette switch live (out of scope).

## Schnittstellen

- `core/ColourScheme.hpp`: `CustomColours`, `ColourTarget`, `PreviewPalette`, `EditorPalette`, `parseHexColour`, `toHex`, `contrastRatio`, `isDark`, `mix`, `ensureContrast`, `derivePreviewPalette`, `deriveEditorPalette`, `defaultPreviewColours(Theme)`. `Q_DECLARE_METATYPE` for `CustomColours` and `ColourTarget`.
- `SettingsManager`: `customColours(ColourTarget)`, `setCustomColours(ColourTarget, const CustomColours&)`.
- `PreviewWidget`: `void setCustomColours(const core::CustomColours&)`.
- `PreviewBridge`: `Q_PROPERTY(QVariantMap colours READ colours NOTIFY coloursChanged)`, C++-only setter `setColours(const QVariantMap&)`.
- `SourceEditorWidget`: `void setCustomColours(const core::CustomColours&)`, `QPalette defaultPalette() const` (the inherited default, derived on every call; used by `MainWindow` for the dialog's editor defaults).
- `PreferencesDialog`: `setCustomColours`, `customColours`, `setDefaultColours`, signal `customColoursChanged`.

## Datenmodell

New settings (added to the settings table of the shared design when this feature is archived):

| Key | Type | Default |
|---|---|---|
| `colours/previewBackground` | `#rrggbb` | unset (theme) |
| `colours/previewText` | `#rrggbb` | unset (theme) |
| `colours/editorBackground` | `#rrggbb` | unset (system palette) |
| `colours/editorText` | `#rrggbb` | unset (system palette) |

Invalid values count as unset. `settings/version` stays 1 (only new keys).

## Umsetzung der Akzeptanzkriterien

| AC | Umsetzung | Test |
|---|---|---|
| AC-1 | "Colours" group in `PreferencesDialog` | `tst_preferencesdialog` (groups, buttons, "Default" text, swatch/hex after `setCustomColours`) |
| AC-2 | bridge property `colours`, `preview.js`, `preview.css`; `SourceEditorWidget::setCustomColours`; wiring in `MainWindow` | `tst_previewwidget` (computed `color`/`background-color` of `#content` change, no new `contentChanged`, scroll ratio kept, editor palette unchanged), `tst_sourceeditorwidget` (palette set, preview untouched), `tst_mainwindow` (dialog signal reaches only the targeted panel) |
| AC-3 | defaults per theme / inherited palette | `tst_colourscheme` (`defaultPreviewColours`), `tst_previewwidget` (only background set: text follows theme switch light↔dark), `tst_sourceeditorwidget` (only text set: background from default palette) |
| AC-4 | `derivePreviewPalette`, `ensureContrast` (8-bit quantised), `preview.css` overrides | `tst_colourscheme` (grid after `#rrggbb` round trip: every derived text colour ≥ 4.5:1 against its background, border ≥ 1.5:1), `tst_previewwidget` (computed link/code/table border colours equal the published palette) |
| AC-5 | `:root` rules in custom mode, `setBackgroundColor` | `tst_previewwidget` (computed background of `html`/`body` and `color-scheme` follow `scheme`; page background colour equals custom background) |
| AC-6 | `deriveEditorPalette`, editor `QPalette` | `tst_colourscheme` (selection contrast grid), `tst_sourceeditorwidget` (Base/Text/Highlight/HighlightedText) |
| AC-7 | Reset button, empty `CustomColours` | `tst_preferencesdialog` (reset emits empty choice for its target only), `tst_previewwidget` (class removed, theme colours back), `tst_sourceeditorwidget` (default palette restored), `tst_settingsmanager` (keys removed) |
| AC-8 | contrast hint label | `tst_preferencesdialog` (hint visible for `#777777` on `#888888`, hidden for black/green, partial pair judged with defaults) |
| AC-9 | `SettingsManager`, `parseHexColour` | `tst_settingsmanager` (round trip per target, invalid strings such as `red`, `#12345`, `#1234567`, `#ggg000`, `red;} body{display:none` count as unset), `tst_colourscheme` (`parseHexColour`) |
| AC-10 | read-only property, `toHex` only, JS re-validation, CSP unchanged | `tst_previewwidget` (CSP meta unchanged, `colours` not writable from the page, an invalid map leaves the page in theme colours) |
| AC-11 | `tr()` | `tst_translations` |

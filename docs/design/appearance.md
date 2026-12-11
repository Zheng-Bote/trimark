---
feature: appearance
status: active
archive-after:
touches:
  - src/core/**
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
---

# Tech Spec — App-wide theme and editor font size (`appearance`)

Setzt das PRD `docs/prd/appearance.md` um. Die Verfassung hat Vorrang; diese Tech Spec darf sie präzisieren, nie lockern.

## Architektur

Builds on the shared design `docs/notes/mvp-reader-architecture.md` and on `docs/design/custom-colours.md` (editor default from the inherited palette, `changeEvent(QEvent::PaletteChange)`). No new dependency, no extension interface change, no preview capability change, hence no ADR.

**App-wide colour scheme.** Today `ThemeManager` (core) only resolves the effective theme for the preview; `MainWindow` forwards `themeChanged` to `PreviewWidget::applyTheme`. New: the preference also sets the application's colour scheme through Qt's own mechanism, `QStyleHints::setColorScheme(Qt::ColorScheme)` (Qt ≥ 6.8, so within the Qt 6.10 minimum):

- New `src/ui/ApplicationAppearance.{hpp,cpp}` with one function `void applyColourScheme(core::ThemePreference)`: Light → `setColorScheme(Qt::ColorScheme::Light)`, Dark → `Dark`, System → `unsetColorScheme()`. It lives in `ui` because it changes application-wide state; `core` keeps only the pure resolution.
- **Fallback for platforms that do not honour the request** (Qt documents that `setColorScheme` may have no effect, e.g. some Linux platform themes and the `offscreen` platform used by tests): after the request, if a forced scheme was asked for and `QStyleHints::colorScheme()` still differs, `applyColourScheme` sets an explicit application palette built by `ui::fallbackPalette(core::Theme)` (a complete light or dark `QPalette` for all colour roles and groups, dark values aligned with the GitHub dark canvas `#0d1117` / text `#f0f6fc`, light with `#ffffff` / `#1f2328`). `fallbackPalette` sets every colour role from `0` to `QPalette::NColorRoles - 1` in every group, with a default mapping for roles it does not name explicitly, so a role added by a later Qt version is covered without code changes. A fallback palette is removed — with `QApplication::setPalette(QPalette())` (empty resolve mask → platform palette again) — on System **and** whenever a forced scheme is honoured by the platform (`QStyleHints::colorScheme()` equals the request, e.g. because the operating system is already in that scheme), so switching Dark → Light never leaves the dark fallback behind. To know which palette TriMark installed, `applyColourScheme` stores the palette that `QApplication::palette()` reports right after installing the fallback as the dynamic property `trimarkFallbackPalette` on the application object (the application object is the only process-wide state the constitution allows), and removes a palette only if the property is set and still equals `QApplication::palette()`; afterwards the property is cleared. A palette set by someone else is never reset.
- `ThemeManager::resolve` already gives Light/Dark for a forced preference; with the scheme forced via `QStyleHints`, `colorSchemeChanged` fires and is ignored for forced preferences as today, so the preview theme stays consistent.
- `MainWindow` calls `applyColourScheme` at start (stored preference; `Application` already resolved the preview theme before the window exists, which is fine because the preview is created later) and whenever the preference changes, before `ThemeManager::setPreference`, so the preview and the widgets switch in the same event-loop turn. While a forced preference (Light/Dark) is active, `MainWindow` also calls `applyColourScheme` again on `QStyleHints::colorSchemeChanged`: on a platform that ignores the request but reports the operating system's scheme, a later system switch is detected and the fallback is installed or removed (no re-entrancy: the call is skipped while it is running).
- When the theme preference changes while the Preferences dialog is open, `MainWindow` passes the new defaults of **both** targets (preview and editor) to the dialog, so the contrast hint and the colour pickers judge the current pair.
- Widgets: Explorer, Contents and the editor have no explicit palettes, so they inherit the application palette. The editor's custom colours keep working unchanged: the inherited default (`QApplication::palette(editor)`) now reflects the chosen theme, and `SourceEditorWidget::changeEvent(PaletteChange)` re-applies a partial custom choice (AC-4). The preview keeps `applyTheme` plus custom colours as today.
- `IconProvider` already tints icons from the palette; icons are re-tinted on `QEvent::ApplicationPaletteChange` if they are not already (check and fix in `MainWindow`, so toolbar icons stay visible in both schemes).

**Editor font size.** `SourceEditorWidget::setFontSize(int points)`: copies the current editor font, sets the point size, applies it with `QPlainTextEdit::setFont` and keeps the text cursor and the vertical scroll position (the editor does not wrap lines, so the vertical scroll bar value is the first visible block and is restored directly). Positive sizes are clamped to 8–32 pt; `0` (or less) means the platform default. The effective point size of a font is `font.pointSize()` if positive, else `QFontInfo(font).pointSize()` (fonts defined in pixels on some Linux systems); `fontSize()` reports it the same way, and the platform default is the effective point size of `QFontDatabase::systemFont(QFontDatabase::FixedFont)`. The tab stop distance, if set from the font metrics, is recomputed.

## Schnittstellen

- `ui/ApplicationAppearance.hpp`: `void applyColourScheme(core::ThemePreference preference)`, `[[nodiscard]] QPalette fallbackPalette(core::Theme theme)`.
- `SourceEditorWidget`: `void setFontSize(int points)`, `[[nodiscard]] int fontSize() const`.
- `SettingsManager`: `int editorFontSize() const` (0 = platform default), `void setEditorFontSize(int points)`; constants `kEditorFontSizeMin = 8`, `kEditorFontSizeMax = 32`.
- `PreferencesDialog`: in a "Source editor" group (the colour sub-group stays where it is), "Font size:" `QSpinBox` 8–32 with suffix " pt", initialised with the effective size; signal `editorFontSizeChanged(int)`. `MainWindow` persists and forwards it.

## Datenmodell

New setting (added to the settings table of the shared design when this feature is archived):

| Key | Type / range | Default |
|---|---|---|
| `editor/fontSizePt` | int 8–32 | unset (platform fixed-width font size) |

An invalid value counts as unset. `appearance/theme` is unchanged. `settings/version` stays 1.

## Umsetzung der Akzeptanzkriterien

| AC | Umsetzung | Test |
|---|---|---|
| AC-1 | `applyColourScheme`, `fallbackPalette`, wiring in `MainWindow` | `tst_applicationappearance` (new; Dark/Light: `QApplication::palette()` Window/Base dark resp. light and Text contrasting, either via the honoured scheme or the fallback), `tst_mainwindow` (Explorer, Contents and editor palettes dark with "Dark", preview theme Dark) |
| AC-2 | System → `unsetColorScheme`, fallback palette removed, re-apply on `colorSchemeChanged` | `tst_applicationappearance` (Dark → System restores the original application palette and an unset scheme; System never resets a palette it did not set; fallback Dark → honoured Light removes the fallback), `tst_mainwindow` (start with stored `dark` gives a dark window) |
| AC-3 | existing preference path | `tst_mainwindow` (switch without restart, persisted value) |
| AC-4 | inherited editor default, preview custom colours | `tst_mainwindow` (editor with only custom text: background follows Light→Dark; preview custom colours unchanged by the switch) |
| AC-5 | `SourceEditorWidget::setFontSize`, settings, Preferences | `tst_sourceeditorwidget` (size applied, cursor and scroll kept, 0 = platform default), `tst_settingsmanager` (range, fallback), `tst_preferencesdialog` (spin box, signal), `tst_mainwindow` (preview font unchanged, persisted) |
| AC-6 | `tr()` | `tst_translations` |

Tests that change the application palette or colour scheme restore it in cleanup (RAII guard, as in `tst_sourceeditorwidget`).

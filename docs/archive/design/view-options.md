---
feature: view-options
status: archived
archive-after:
touches:
  - src/core/LayoutState.hpp
  - src/core/LayoutState.cpp
  - src/core/SettingsManager.hpp
  - src/core/SettingsManager.cpp
  - src/widgets/PreviewBridge.hpp
  - src/widgets/PreviewBridge.cpp
  - src/widgets/PreviewWidget.hpp
  - src/widgets/PreviewWidget.cpp
  - src/ui/IconProvider.hpp
  - src/ui/IconProvider.cpp
  - src/ui/MainWindow.hpp
  - src/ui/MainWindow.cpp
  - src/CMakeLists.txt
  - resources/**
  - i18n/**
  - tests/**
  - docs/arc42.md
  - README.md
  - CHANGELOG.md
release: 0.6.0
---

# Tech Spec — Explorer switch and full-width preview (`view-options`)

## Kontext

PRD `docs/prd/view-options.md`, issue #71. Constitution, architecture 5: the layout is data. Today `LayoutMode` alone decides which panels are visible, and `preview.css` limits `#content.markdown-body` to 860 px.

## Architektur

**Explorer switch.** `LayoutState` gets two flags, one per single view. `visiblePanels` adds the Explorer in `PreviewOnly` and `SourceOnly` when the flag of that mode is set. `PreviewSource` and `All` stay the two states with and without the Explorer, so no second representation of "Three Panel" exists.

| Mode | Explorer visible | Switch does |
|---|---|---|
| `ExplorerOnly` | yes | nothing (disabled) |
| `PreviewOnly` | `explorerWithPreview` | toggles the flag |
| `SourceOnly` | `explorerWithSource` | toggles the flag |
| `PreviewSource` | no | mode becomes `All` |
| `All` | yes | mode becomes `PreviewSource` |

`LayoutManager` needs no change: it already works on `visiblePanels`. Swap between Preview only and Source only changes the mode; each view then uses its own flag. `MainWindow::updateLayoutActions` sets the state of both switches. It no longer blocks the signals of the actions: the action group and the toolbar buttons need them when the mode changes through the switch.

**Full width.** The setting takes the path of the front matter switch: `SettingsManager` → `PreviewWidget` → property of `PreviewBridge` → `preview.js`, which toggles the class `trimark-full-width` on the article. `preview.css` sets `max-width: none` for it; the padding stays. The script saves and restores the scroll ratio as for the font size. The property is a read-only boolean; the preview gets no new capability, so no ADR is needed.

## Schnittstellen

```cpp
struct LayoutState {
    // existing: mode, order, sizes
    bool explorerWithPreview{false};
    bool explorerWithSource{false};
};
[[nodiscard]] bool isPanelVisible(const LayoutState& state, PanelId panel);
[[nodiscard]] LayoutState withExplorer(LayoutState state, bool visible);

// SettingsManager
[[nodiscard]] bool previewFullWidth() const;
void setPreviewFullWidth(bool enabled);

// PreviewWidget, PreviewBridge
void setFullWidth(bool enabled);
```

| Setting | Type | Default |
|---|---|---|
| `layout/explorerWithPreview` | bool | `false` |
| `layout/explorerWithSource` | bool | `false` |
| `preview/fullWidth` | bool | `false` |

| Action | Object name | Shortcut |
|---|---|---|
| Explorer / Explorer | `actionToggleExplorer` | Ctrl+9 |
| Full-Width Preview / Vorschau in voller Breite | `actionFullWidthPreview` | Ctrl+0 |

Both are checkable and not part of the exclusive group of the views. In the toolbar they follow Swap.

## Fehlerbehandlung

Invalid stored values count as `false`. An older TriMark version ignores the new keys.

## Teststrategie

| AC | Tests |
|---|---|
| AC-1, AC-2 | `tst_layoutstate` (pure functions), `tst_mainwindow` (switch, state per view, disabled state) |
| AC-3 | `tst_settingsmanager`, `tst_mainwindow` (Reset Layout) |
| AC-4 | `tst_layoutmanager` (same widgets, sizes), `tst_mainwindow` (unsaved text) |
| AC-5 | `tst_previewwidget` (computed width in a panel wider than 860 px, scroll ratio), `tst_settingsmanager`, `tst_mainwindow` |
| AC-6 | `tst_mainwindow` (names, shortcuts), `tst_iconprovider`, translation test |

---
feature: mvp-reader
status: draft
archive-after:
touches: ["CMakeLists.txt", "src/**", "tests/**", "resources/**", "i18n/**"]
---

# Tech Spec — MVP Markdown reader and editor (`mvp-reader`)

Setzt das PRD `docs/prd/mvp-reader.md` um. Die Verfassung hat Vorrang; diese Tech Spec darf sie präzisieren, nie lockern. Stack and preview approach: ADR 0002; preview image scope and Qt Svg: ADR 0003.

## Architektur

Layers and targets (constitution, Architecture rules 1–3):

| Target | Paths | Qt modules | Content |
|---|---|---|---|
| `trimark_core` (static lib) | `src/core/**`, `src/extensions/**` | Core, Gui, Concurrent | documents, rendering, settings, layout state, theme, policies, extension interfaces and built-in extensions |
| `TriMark` (executable) | `src/widgets/**`, `src/ui/**`, `src/app/**`, `src/main.cpp` | + Widgets, WebEngineWidgets, WebChannel, Svg | panels, main window, dialogs, composition root |

```mermaid
flowchart LR
  subgraph app
    Application
  end
  subgraph ui
    MainWindow --> LayoutManager
    MainWindow --> PreferencesDialog
    MainWindow --> IconProvider
  end
  subgraph widgets
    ExplorerWidget --> MarkdownFileFilterProxy
    PreviewWidget --> PreviewPage
    PreviewWidget --> PreviewSchemeHandler
    PreviewWidget --> PreviewBridge
    SourceEditorWidget
  end
  subgraph core
    DocumentManager
    AutoSaveController
    RenderScheduler --> RenderPipeline --> MarkdownRenderer
    ExtensionRegistry
    SettingsManager
    LayoutState
    ThemeManager
    ResourcePolicy
    LinkPolicy
  end
  subgraph extensions
    GithubThemeAssets
    LocalImageUrlRewriter
  end
  Application --> MainWindow
  Application --> core
  MainWindow --> widgets
  ui --> core
  widgets --> core
  extensions --> ExtensionRegistry
```

### Source tree

```text
src/
├── main.cpp                       registers the trimark: URL scheme, creates QApplication + Application
├── app/Application.{hpp,cpp}      composition root: owns all core objects and MainWindow, installs translators
├── core/
│   ├── Document.hpp               value type: path, text, TextFormat (BOM, LineEnding), readOnly
│   ├── TextCodec.{hpp,cpp}        decode/encode with BOM + line-ending detection and UTF-8 validation
│   ├── DocumentManager.{hpp,cpp}  load/save (QSaveFile), current document, dirty state, QFileSystemWatcher
│   ├── AutoSaveController.{hpp,cpp}
│   ├── MarkdownRenderer.{hpp,cpp} cmark-gfm wrapper (pure, reentrant)
│   ├── RenderPipeline.{hpp,cpp}   preprocessors -> MarkdownRenderer -> postprocessors (immutable, thread-safe)
│   ├── RenderScheduler.{hpp,cpp}  debounce + QtConcurrent + generation counter
│   ├── LayoutState.{hpp,cpp}      PanelId, LayoutMode, order, sizes; pure functions + (de)serialisation
│   ├── SettingsManager.{hpp,cpp}  typed, validated access to QSettings
│   ├── ThemeManager.{hpp,cpp}     ThemePreference + QStyleHints::colorScheme -> effective Theme
│   ├── ResourcePolicy.{hpp,cpp}   which local images the preview may load: document dir + sub-dirs (AC-7, ADR 0003)
│   ├── LinkPolicy.{hpp,cpp}       classify clicked URLs: external / local Markdown / blocked (AC-15)
│   └── extensions/
│       ├── IMarkdownPreprocessor.hpp
│       ├── IHtmlPostprocessor.hpp
│       ├── IPreviewAssetProvider.hpp
│       ├── Command.hpp
│       └── ExtensionRegistry.{hpp,cpp}
├── extensions/builtin/
│   ├── GithubThemeAssets.{hpp,cpp}      IPreviewAssetProvider: github-markdown light/dark CSS
│   └── LocalImageUrlRewriter.{hpp,cpp}  IHtmlPostprocessor: img src -> trimark://doc/... or removed
├── widgets/
│   ├── ExplorerWidget.{hpp,cpp}
│   ├── MarkdownFileFilterProxy.{hpp,cpp}  QSortFilterProxyModel over QFileSystemModel
│   ├── PreviewWidget.{hpp,cpp}
│   ├── PreviewPage.{hpp,cpp}             QWebEnginePage: blocks navigation, emits linkActivated
│   ├── PreviewSchemeHandler.{hpp,cpp}    QWebEngineUrlSchemeHandler for trimark://app and trimark://doc
│   ├── PreviewBridge.{hpp,cpp}           QObject exposed via QWebChannel
│   └── SourceEditorWidget.{hpp,cpp}
└── ui/
    ├── MainWindow.{hpp,cpp}       actions, menus, toolbar, drag & drop, status/title
    ├── LayoutManager.{hpp,cpp}    applies LayoutState to one QSplitter
    ├── PreferencesDialog.{hpp,cpp}
    ├── AboutDialog.{hpp,cpp}
    └── IconProvider.{hpp,cpp}     bundled SVGs tinted with the palette text colour
resources/
├── resources.qrc
├── preview/shell.html, preview/preview.js
├── css/github-markdown-light.css, css/github-markdown-dark.css   (github-markdown-css, MIT)
└── icons/*.svg                    own icons, stroke/fill "currentColor"
tests/tst_*.cpp
```

### Rendering flow

1. `SourceEditorWidget::textEdited` (user edits only; programmatic `setDocument` does not emit) → `DocumentManager::setText` (marks dirty) and `RenderScheduler::requestRender(text, baseDir)`.
2. `RenderScheduler` restarts a single-shot `QTimer` (debounce from settings, 300–500 ms, default 300). On timeout it increments `generation_`, captures `std::shared_ptr<const RenderPipeline>` and runs `pipeline->render(input)` via `QtConcurrent::run`. A `QFutureWatcher` delivers the result; results with `generation != generation_` are dropped (AC-6). Opening a file renders immediately (no debounce).
3. `PreviewWidget::setContent(RenderResult)` emits `PreviewBridge::contentChanged(html, baseUrl)`. `preview.js` replaces `<article class="markdown-body">` innerHTML and restores `scrollTop` (relative scroll ratio when the height changes). The page shell is loaded once (`trimark://app/shell.html`).
4. Theme: `ThemeManager::themeChanged` → `PreviewBridge::themeChanged(cssUrl)` → `preview.js` swaps the `<link>` href (AC-11). Widgets follow the Qt palette automatically.

`cmark_gfm_core_extensions_ensure_registered()` is called once in the `RenderPipeline` factory on the GUI thread before any worker render (the registry is global and not thread-safe on first use). Each render creates and frees its own parser (RAII wrappers with `std::unique_ptr` + custom deleters).

### Layout management

- `LayoutState { LayoutMode mode; std::array<PanelId,3> order; std::map<LayoutMode, QList<int>> sizes; }`. Visible panels for a mode: ExplorerOnly / PreviewOnly / SourceOnly → one; `PreviewSource` → Preview + Source; `All` → three. They are laid out in `order`.
- Pure functions: `visiblePanels(state)`, `swapPreviewSource(state)`, `withMode(state, mode)`, `defaultLayout()`, `isValidOrder(order)`.
- `LayoutManager::apply(state)`: for each `PanelId` in `order`, `splitter->insertWidget(i, panel)` (moves existing widgets, never recreates), `setVisible` per mode, `setSizes(sizes[mode])` if stored. Before a mode switch it saves the current `splitter->sizes()` into `sizes[oldMode]` (AC-8, AC-9).

### Document handling

- `TextCodec::decode(QByteArray) -> std::expected<DecodedText, DecodeError>` detects a UTF-8 BOM, validates UTF-8 with `QStringDecoder` (`hasError()`), detects the dominant line ending; text is normalised to `\n` in memory. `encode(text, TextFormat)` restores BOM and line endings (AC-16). Invalid UTF-8 → decoded with replacement characters, `readOnly = true`, warning.
- `DocumentManager::save()` writes via `QSaveFile`, `commit()` result checked; on failure emits `saveFailed(QString)` and keeps `dirty` (AC-12). After its own save it records the written size + SHA-256 so the following watcher notification is recognised as its own.
- `QFileSystemWatcher` watches the current file. On `fileChanged`: re-add the path if it exists again (editors replacing files atomically drop the watch), compare hash; if different → `externalChange(hasLocalChanges)`. `MainWindow` resolves: no local changes → reload; local changes → `AutoSaveController::pause()` and a `QMessageBox` with "Reload from disk" / "Keep my version" ("Keep my version" saves on the next auto save). File removed → `fileRemoved()`, content stays, status-bar warning, auto save paused until the user saves elsewhere or the file reappears (AC-13).
- `AutoSaveController`: single-shot `QTimer` restarted on each edit (default 2000 ms, setting `editor/autosaveDelayMs`, 500–60000), plus forced save on file switch and on `QCoreApplication::aboutToQuit` / `MainWindow::closeEvent` (AC-12).

### Preview security

- `MarkdownRenderer` options: `CMARK_OPT_DEFAULT` + `CMARK_OPT_VALIDATE_UTF8`, never `CMARK_OPT_UNSAFE` → raw HTML blocks/inline are replaced by `<!-- raw HTML omitted -->` and `javascript:`/`vbscript:`/`file:`/`data:` (except images) link URLs are emptied; extension `tagfilter` on as a second layer (AC-4).
- URL scheme `trimark` registered before `QApplication` (`QWebEngineUrlScheme`, flags `SecureScheme | LocalScheme`; deliberately without `ContentSecurityPolicyIgnored`, so the CSP stays active). Hosts: `app` (read-only Qt resources under `:/preview`, `:/css` and `:/qtwebchannel/qwebchannel.js`) and `doc` (local files, checked by `ResourcePolicy`).
- `shell.html` sets `Content-Security-Policy: default-src 'none'; script-src trimark://app; style-src trimark://app 'unsafe-inline'; img-src trimark://doc trimark://app; connect-src 'none'`.
- `QWebEngineSettings`: `LocalContentCanAccessRemoteUrls=false`, `LocalContentCanAccessFileUrls=false`, `JavascriptCanOpenWindows=false`, `JavascriptCanAccessClipboard=false`, `PluginsEnabled=false`. JavaScript stays on for `preview.js` only (CSP).
- `LocalImageUrlRewriter` (postprocessor) rewrites `<img src>`: relative paths are resolved against the document directory, absolute paths and `file:` URLs taken as is; if `ResourcePolicy::isAllowed(documentDir, path)` holds, the result becomes `trimark://doc/<percent-encoded absolute path>`, otherwise and for remote or other schemes the `src` is removed (`src=""` plus `data-blocked`). `PreviewSchemeHandler` checks every `doc` request again (ADR 0003: canonical path, after resolving `..` and symlinks, inside the directory of the currently shown document or a sub-directory; MIME type `image/*` by content) and fails others with `QWebEngineUrlRequestJob::UrlInvalid`/`RequestDenied` (AC-7).
- `PreviewPage::acceptNavigationRequest` allows only the initial shell load; link clicks are classified by `LinkPolicy`: `http`/`https`/`mailto` → `QDesktopServices::openUrl`; relative or `trimark://doc` path to a Markdown file inside the root → `openFileRequested(path)` (fragment ignored in the MVP); everything else is ignored (AC-15).

### Extension interfaces

```cpp
namespace trimark::ext {
struct RenderInput { QString markdown; QString documentPath; QString rootPath; };
class IMarkdownPreprocessor { public: virtual ~IMarkdownPreprocessor() = default;
  virtual QString id() const = 0; virtual QString process(QString markdown, const RenderInput&) const = 0; };
class IHtmlPostprocessor { public: virtual ~IHtmlPostprocessor() = default;
  virtual QString id() const = 0; virtual QString process(QString html, const RenderInput&) const = 0; };
struct PreviewAsset { enum class Kind { Css, Script }; Kind kind; QString url; std::optional<Theme> theme; };
class IPreviewAssetProvider { public: virtual ~IPreviewAssetProvider() = default;
  virtual QString id() const = 0; virtual std::vector<PreviewAsset> assets() const = 0; };
struct Command { QString id; QString text; QString iconName; QKeySequence shortcut; std::function<void()> trigger; };
}
```

- Processors must be stateless and thread-safe (`const`), because the pipeline runs on worker threads. Order: registration order.
- `ExtensionRegistry` owns extensions (`std::unique_ptr`), builds immutable `RenderPipeline` snapshots (`std::shared_ptr<const RenderPipeline>`) and collects assets and commands. Registration happens in `Application` at start-up; no dynamic plugin loading in the MVP.
- `MainWindow` turns `Command`s into `QAction`s in an "Extensions" menu (AC-21). The built-in toolbar/menu actions stay in `MainWindow`.

## Schnittstellen

- Signals (selection): `ExplorerWidget::fileActivated(QString)`, `SourceEditorWidget::textEdited(QString)`, `DocumentManager::{documentLoaded, dirtyChanged(bool), saved, saveFailed(QString), externalChange(bool hasLocalChanges), fileRemoved}`, `RenderScheduler::rendered(RenderResult)`, `ThemeManager::themeChanged(Theme)`, `PreviewPage::{linkActivated(QUrl), openFileRequested(QString)}`.
- JS bridge (`PreviewBridge`, object name `trimark`): signals `contentChanged(QString html, QString baseUrl)`, `themeChanged(QString cssUrl)`, `assetsChanged(QStringList scripts)`; no invokable slots in the MVP (no data flows from page to C++ except navigation requests).
- Shortcuts: Open Folder `QKeySequence::Open`, Reload `QKeySequence::Refresh` (+ Ctrl+R), Exit `QKeySequence::Quit`, Preferences `QKeySequence::Preferences`, Explorer/Preview/Source only Ctrl+1/2/3, Two Panel Ctrl+4, Three Panel Ctrl+5, Swap Ctrl+Shift+S (AC-17).
- Icons: `IconProvider::icon(IconId)` renders `:/icons/<name>.svg` with `currentColor` replaced by `palette().windowText()` via `QSvgRenderer`, cached per theme, regenerated on `QEvent::PaletteChange` (AC-18).

## Datenmodell

Enums (`enum class`): `PanelId {Explorer, Preview, Source}`, `LayoutMode {ExplorerOnly, PreviewOnly, SourceOnly, PreviewSource, All}`, `ThemePreference {System, Light, Dark}`, `Theme {Light, Dark}`, `LineEnding {Lf, CrLf}`.

`QSettings` keys (organisation domain `net.hase-zheng`, application `TriMark`); every read is validated, invalid → default (AC-10):

| Key | Type | Default |
|---|---|---|
| `window/geometry` | QByteArray (`saveGeometry`) | none |
| `window/maximized` | bool | false |
| `layout/mode` | string (`explorer`, `preview`, `source`, `preview-source`, `all`) | `all` |
| `layout/order` | string list of `explorer`, `preview`, `source` (permutation) | `explorer, preview, source` |
| `layout/sizes/<mode>` | int list | equal split |
| `session/lastFolder` | path | none (ignored if missing) |
| `appearance/theme` | `system` / `light` / `dark` | `system` |
| `editor/autosaveDelayMs` | int 500–60000 | 2000 |
| `preview/debounceMs` | int 300–500 | 300 |

No other persistence; no migrations needed (version key `settings/version = 1` for later).

## Umsetzung der Akzeptanzkriterien

| AC | Umsetzung | Test |
|---|---|---|
| AC-1 | `MarkdownFileFilterProxy`, `QFileSystemModel` (asynchronous gatherer) | `tst_markdownfilefilterproxy` |
| AC-2 | `MainWindow` wiring `fileActivated` → `DocumentManager::open` → editor + render | `tst_mainwindow` |
| AC-3 | `MarkdownRenderer` with GFM extensions | `tst_markdownrenderer` |
| AC-4 | renderer safe mode + `tagfilter`, CSP in `shell.html` | `tst_markdownrenderer` |
| AC-5 | `RenderScheduler` debounce, `preview.js` scroll restore | `tst_renderscheduler` |
| AC-6 | `RenderScheduler` generation counter, `QtConcurrent` | `tst_renderscheduler` |
| AC-7 | `LocalImageUrlRewriter`, `ResourcePolicy`, `PreviewSchemeHandler` | `tst_resourcepolicy`, `tst_localimageurlrewriter` |
| AC-8 | `LayoutState`, `LayoutManager`, actions | `tst_layoutstate`, `tst_layoutmanager` |
| AC-9 | `LayoutState::swapPreviewSource`, `PreferencesDialog`, `LayoutManager` | `tst_layoutstate`, `tst_layoutmanager` |
| AC-10 | `SettingsManager` | `tst_settingsmanager` |
| AC-11 | `ThemeManager`, `GithubThemeAssets`, `PreviewBridge::themeChanged` | `tst_thememanager` |
| AC-12 | `AutoSaveController`, `DocumentManager::save` | `tst_autosavecontroller`, `tst_documentmanager` |
| AC-13 | `DocumentManager` watcher + hash, conflict dialog | `tst_documentmanager` |
| AC-14 | `MainWindow::dragEnterEvent/dropEvent` | `tst_mainwindow` |
| AC-15 | `LinkPolicy`, `PreviewPage` | `tst_linkpolicy` |
| AC-16 | `TextCodec` | `tst_textcodec` |
| AC-17 | `MainWindow` menus/shortcuts, `AboutDialog` | `tst_mainwindow` |
| AC-18 | `IconProvider`, `resources/icons` | `tst_iconprovider` |
| AC-19 | `RenderScheduler` (worker thread), `MarkdownRenderer` | `tst_renderscheduler` (5 MB input, render thread ≠ GUI thread, completes < 5 s) |
| AC-20 | `tr()` everywhere, translators in `Application` | `tst_translations` (no `unfinished` entries in `i18n/*.ts`) |
| AC-21 | `ExtensionRegistry`, `RenderPipeline`, `MainWindow` extension menu | `tst_extensionregistry`, `tst_mainwindow` |

Tests run with `QT_QPA_PLATFORM=offscreen`; tests that create a `QWebEngineView` set `QTWEBENGINE_CHROMIUM_FLAGS=--headless` (Linux CI: under `xvfb-run` if needed). Each test function carries `// mvp-reader AC-<n>: …` in the line above it.

## Sicherheit

- Security rule 1 (untrusted content): safe mode + `tagfilter` + CSP + restricted `QWebEngineSettings`; the page cannot reach the network, `file:` URLs or Qt objects other than the signal-only `PreviewBridge`.
- Security rule 2 (links): `LinkPolicy` + `PreviewPage::acceptNavigationRequest`.
- Security rule 3 (secrets): not affected.
- Security rule 4 (licences): new bundled asset `github-markdown-css` (MIT, licence text in `resources/css/LICENSE`); Qt Svg module (LGPLv3, like the rest of Qt). No new third-party library.
- Strict rule 8 (no data loss): `QSaveFile`, hash-based self-change detection, conflict dialog, auto save paused on conflicts and deletion.

## Offene Punkte

- None at the moment. (Image scope and Qt Svg decided in ADR 0003.)

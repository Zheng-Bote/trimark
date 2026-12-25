---
status: active
---

# MVP reader — shared architecture

Shared technical design of the TriMark MVP. It was the Tech Spec of the former feature `mvp-reader`, which was split on 2026-12-10 into four sdd features (one per pull request): `mvp-reader-1-core`, `mvp-reader-2-preview`, `mvp-reader-3-layout`, `mvp-reader-4-persistence`. Features that have not started yet keep their PRD, Tech Spec and Plan in `docs/notes/backlog/`; they move to `docs/prd/`, `docs/design/` and `docs/plans/` in the pull request that implements them, because sdd checks every PRD there for tests. Each feature's Tech Spec (`docs/design/<feature>.md`) names the sections of this document it implements; those sections are binding for that feature as if they were part of its Tech Spec. The constitution and the ADRs take precedence; ADR 0002 (stack, preview approach) and ADR 0003 (preview image scope, Qt Svg) apply.

## Architektur

Layers and targets (constitution, Architecture rules 1–3):

| Target | Paths | Qt modules | Content |
|---|---|---|---|
| `trimark_core` (static lib) | `src/core/**` | Core, Gui, Concurrent | documents, rendering incl. mandatory URL rewriting, settings, layout state, theme, policies, extension interfaces |
| `trimark_extensions` (static lib) | `src/extensions/**` | Core, Gui | built-in extensions; uses only the headers in `src/core/extensions/` (convention, checked in review) |
| `trimark_widgets` (static lib) | `src/widgets/**` | + Widgets, WebEngineWidgets, WebChannel | the three panels, preview page, scheme handler, bridge; links `trimark_core` |
| `trimark_ui` (static lib) | `src/ui/**` | + Widgets, Svg | main window, dialogs; links `trimark_widgets`, `trimark_core` |
| `trimark_app` (static lib) | `src/app/**` | + Widgets | composition root `Application`; links `trimark_ui`, `trimark_widgets`, `trimark_extensions`, `trimark_core` |
| `TriMark` (executable) | `src/main.cpp` | + WebEngineCore (scheme registration) | links `trimark_app` only; everything else comes transitively through the `PUBLIC` links of the libraries |

Each target links the Qt modules its **public headers** use as `PUBLIC`, and nothing it does not use (no WebEngine in `trimark_ui`/`trimark_app`). Qt resources belong to the target that owns them: the GitHub CSS to `trimark_extensions`, `shell.html`/`preview.js` to `trimark_widgets`, icons and `THIRD_PARTY_NOTICES.md` to `trimark_ui` (`UiResources`: registers the static library's resources exactly once, `std::call_once`). The split into static libraries lets the linker enforce the one-way layering and lets each GUI layer be tested on its own.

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
    SidePanelWidget --> ExplorerWidget
    SidePanelWidget --> OutlineWidget
    ExplorerWidget --> MarkdownFileFilterProxy
    PreviewWidget --> PreviewPage
    PreviewWidget --> PreviewSchemeHandler
    PreviewWidget --> PreviewBridge
    SourceEditorWidget
  end
  subgraph core
    DocumentManager --> TextCodec
    AutoSaveController
    RenderScheduler --> RenderPipeline --> MarkdownRenderer --> LocalUrlRewriter
    LocalUrlRewriter --> ResourcePolicy
    LocalUrlRewriter --> LinkPolicy
    ExtensionRegistry
    SettingsManager
    LayoutState
    ThemeManager
  end
  subgraph extensions
    GithubThemeAssets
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
│   ├── Document.hpp               value type: path, text, TextFormat (BOM, LineEnding), readOnly, diskHash
│   ├── TextCodec.{hpp,cpp}        decode/encode with BOM + line-ending detection and UTF-8 validation
│   ├── DocumentManager.{hpp,cpp}  async load/save (QSaveFile), current document, dirty state, QFileSystemWatcher
│   ├── AutoSaveController.{hpp,cpp}
│   ├── MarkdownRenderer.{hpp,cpp} cmark-gfm wrapper (reentrant): parse -> LocalUrlRewriter (AST) -> HTML
│   ├── LocalUrlRewriter.{hpp,cpp} mandatory AST pass for image and link URLs
│   ├── PathGuard.{hpp,cpp}        lexical rejection of unsafe path strings before any file-system access
│   ├── Theme.hpp                  Theme / ThemePreference enums (GUI-free)
│   ├── PreviewUrl.{hpp,cpp}       encode/decode trimark://doc/img|link?path=... (single place for the format)
│   ├── RenderPipeline.{hpp,cpp}   preprocessors -> MarkdownRenderer -> postprocessors (immutable, thread-safe)
│   ├── RenderScheduler.{hpp,cpp}  debounce + own QThreadPool + generation counter
│   ├── LayoutState.{hpp,cpp}      PanelId, LayoutMode, order, per-panel sizes; pure functions + (de)serialisation
│   ├── SettingsManager.{hpp,cpp}  typed, validated access to QSettings
│   ├── BuildInfo.{hpp,cpp}        TriMark, Qt and cmark-gfm versions (keeps rz_config/cmark out of the UI layer)
│   ├── ThemeManager.{hpp,cpp}     ThemePreference + QStyleHints::colorScheme -> effective Theme
│   ├── ResourcePolicy.{hpp,cpp}   which local images the preview may load: document dir + sub-dirs (ADR 0003)
│   ├── LinkPolicy.{hpp,cpp}       classify URLs: external / local Markdown / in-page / blocked
│   └── extensions/
│       ├── IMarkdownPreprocessor.hpp
│       ├── IHtmlPostprocessor.hpp
│       ├── IPreviewAssetProvider.hpp
│       ├── Command.hpp
│       └── ExtensionRegistry.{hpp,cpp}
├── extensions/
│   └── GithubThemeAssets.{hpp,cpp}      IPreviewAssetProvider: github-markdown light/dark CSS
├── widgets/
│   ├── ExplorerWidget.{hpp,cpp}
│   ├── OutlineWidget.{hpp,cpp}           headings of the open document (feature document-outline)
│   ├── SidePanelWidget.{hpp,cpp}         Explorer panel: Files / Contents tabs
│   ├── MarkdownFileFilterProxy.{hpp,cpp}  QSortFilterProxyModel over QFileSystemModel
│   ├── PreviewWidget.{hpp,cpp}           owns an off-the-record QWebEngineProfile
│   ├── PreviewPage.{hpp,cpp}             QWebEnginePage: blocks navigation and new windows, emits link signals
│   ├── PreviewSchemeHandler.{hpp,cpp}    QWebEngineUrlSchemeHandler for trimark://app and trimark://doc
│   ├── PreviewBridge.{hpp,cpp}           QObject exposed via QWebChannel (read-only properties with notify signals)
│   └── SourceEditorWidget.{hpp,cpp}
└── ui/
    ├── MainWindow.{hpp,cpp}       actions, menus, toolbar, drag & drop, status/title, close handling
    ├── LayoutManager.{hpp,cpp}    applies LayoutState to one QSplitter
    ├── PreferencesDialog.{hpp,cpp}
    ├── AboutDialog.{hpp,cpp}      versions + third-party notices
    ├── IconProvider.{hpp,cpp}     QIconEngine rendering bundled SVGs with the current palette
    └── UiResources.{hpp,cpp}      registers the icons and notices of trimark_ui once
resources/                         added with qt_add_resources (or a .qrc with AUTORCC)
├── preview/shell.html, preview/preview.js
├── css/github-markdown-light.css, css/github-markdown-dark.css   (github-markdown-css, MIT)
├── icons/*.svg                    own icons, stroke/fill "currentColor"
└── licenses/THIRD_PARTY_NOTICES.md   cmark-gfm (BSD-2-Clause), github-markdown-css (MIT), Qt (LGPLv3)
tests/tst_*.cpp
```

`qt_add_translations` lists `SOURCE_TARGETS` with all six targets, so `lupdate` sees every `tr()`.

### Rendering flow

1. `SourceEditorWidget::textEdited` (user edits only; programmatic `setDocument` does not emit) → `DocumentManager::setText` (marks dirty) and `RenderScheduler::requestRender(text, documentPath, rootPath)`.
2. `RenderScheduler` restarts a single-shot `QTimer` (debounce from settings, 300–500 ms, default 300). On timeout it increments `generation_`, captures `std::shared_ptr<const RenderPipeline>` and runs `pipeline->render(input)` on its **own** `QThreadPool` member (max 1 thread). A `QFutureWatcher` delivers the result; results with `generation != generation_` are dropped. Opening a file renders immediately (no debounce). The destructor disconnects the watcher and calls `pool_.waitForDone()`; the task only touches its captured snapshot, its input copy and a shared atomic "latest generation" (captured by value as `std::shared_ptr`, never `this`), so a queued render that is already superseded returns before rendering.
3. `MarkdownRenderer::render` (all in one call, on the worker thread): `std::call_once` → `cmark_gfm_core_extensions_ensure_registered()` (so direct use in tests works too); parse with the GFM extensions; run `LocalUrlRewriter` over the AST (`cmark_iter`, `CMARK_NODE_IMAGE` and `CMARK_NODE_LINK`, `cmark_node_set_url`); render HTML. Parser, document and iterator are held in `std::unique_ptr` with custom deleters.
4. `PreviewWidget::setContent(RenderResult)` stores the current document directory for the scheme handler, then updates the bridge's `html` property, which emits `PreviewBridge::contentChanged(html)`. Initial state: `preview.js` reads the read-only properties `html`, `styles` and `scripts` once in the `QWebChannel` callback and then connects to their notify signals, so nothing is lost if the channel connects after `loadFinished`. No content is sent with `runJavaScript`. `preview.js` replaces the innerHTML of `<article class="markdown-body">` and restores `scrollTop` (relative scroll ratio when the height changes). The page shell is loaded once (`trimark://app/preview/shell.html`); there is **no** `<base>` element, so `#fragment` links scroll inside the page.
5. Theme and assets: `ThemeManager::themeChanged` or a registry change → `PreviewBridge::stylesChanged(QStringList cssUrls)` with all CSS assets for the effective theme in registration order, `PreviewBridge::scriptsChanged(QStringList scriptUrls)` for script assets; `preview.js` replaces the `<link>` set; `scriptsChanged` is emitted only when the script list actually changes, and a script URL that is already present is never inserted again (scripts initialise once, ADR 0002). Widgets follow the Qt palette automatically. `Qt::ColorScheme::Unknown` counts as light. `ThemeManager` connects directly to `QStyleHints::colorSchemeChanged(Qt::ColorScheme)` and resolves the effective theme from that parameter (`ThemeManager::resolve(preference, scheme)`), so the handling is testable without a platform that can change the colour scheme.

### URL rewriting (core, mandatory, before HTML rendering)

cmark-gfm's safe mode empties `javascript:`, `vbscript:`, `file:` and `data:` URLs during HTML rendering. Local URLs are therefore rewritten on the AST **before** rendering, by `LocalUrlRewriter`, which is part of `MarkdownRenderer` and not an extension (extensions cannot disable it):

| Source URL | Image | Link |
|---|---|---|
| `#fragment` | removed | unchanged (in-page) |
| relative path, absolute path, `file:` URL without host | `ResourcePolicy::isAllowed(docDir, path)` → `trimark://doc/img?path=<enc>`; else URL emptied | resolved against the document dir; Markdown file inside the opened root → `trimark://doc/link?path=<enc>[#frag]`; else URL emptied |
| `http:`, `https:`, `mailto:` | URL emptied (no remote images) | unchanged (opened externally on click) |
| anything else (incl. UNC, `file://host/...`) | URL emptied | URL emptied |

`<enc>` = `QUrl::toPercentEncoding` of the UTF-8 absolute path with `/` separators (Windows: `C:/docs/a.png`), decoded with `QUrlQuery::queryItemValue("path", QUrl::FullyDecoded)`. `PreviewUrl` is the only place that builds or parses these URLs.

`ResourcePolicy::isAllowed(documentDir, requestedPath)` (pure, unit-tested, ADR 0003):

1. Lexical rejection **before any file-system call** by `PathGuard::isLexicallyRejected`, applied to the document directory, the requested path and every path obtained by `toLocalFile()` or percent-decoding: empty paths; any path starting with two slashes of either kind (`//`, `\\`, `/\`, `\/` — covers UNC, `\\?\`, `\\.\`); drive-relative `C:foo`; on Windows also a single leading `/` or `\` (current-drive root). `file:` URLs with a non-empty host are refused as well. A relative path is resolved against the canonical document directory, never against the working directory; without a document directory every local image is refused.
2. Canonicalise **both** `documentDir` (must exist, be a directory) and the target (must exist, be a regular file — no directories, FIFOs, sockets, devices) via `QFileInfo::canonicalFilePath()` (resolves `..` and symlinks; `/var` → `/private/var` on macOS).
3. Containment component-wise: `QDir(canonDocDir).relativeFilePath(canonTarget)` is not empty, not absolute, is not `..` and does not start with `../`; comparison case-insensitive on Windows. No `startsWith` prefix check (`/docs` vs `/docs-secret`).
4. MIME type by content (`QMimeDatabase::mimeTypeForFile(MatchContent)`) in the allowlist `image/png`, `image/jpeg`, `image/gif`, `image/webp`, `image/avif`, `image/bmp`, `image/svg+xml`.

`LinkPolicy::classify(url, rootPath)` returns `External` (`http`, `https`, `mailto`), `LocalMarkdown(path)` (`trimark://doc/link`, canonical path inside the canonical root, extension `.md`/`.markdown`/`.mdown`, same lexical rejections as above, also applied to the root), `InPage` or `Blocked`. `LinkPolicy::classifyLocalPath(localPath, rootPath)` classifies an already decoded local path without splitting at `#` or decoding again; `LocalUrlRewriter` uses it, so file names containing `#` or `%` work. Fragments are kept percent-encoded in `trimark://doc/link` URLs; `PreviewUrl::parse` treats a missing or empty `path`, user info or a port as invalid.

### Preview security

- `MarkdownRenderer` options: `CMARK_OPT_DEFAULT | CMARK_OPT_VALIDATE_UTF8`, never `CMARK_OPT_UNSAFE` → raw HTML is replaced by `<!-- raw HTML omitted -->`, dangerous URLs are emptied; extension `tagfilter` on as a second layer.
- URL scheme `trimark` registered in `main.cpp` before `QApplication`: `QWebEngineUrlScheme` with `setSyntax(Syntax::Host)` and flags `SecureScheme` only (no `LocalScheme`, no `ContentSecurityPolicyIgnored`). Hosts:
  - `app`: exact allowlist of paths (`/preview/shell.html`, `/preview/preview.js`, `/qtwebchannel/qwebchannel.js`, the CSS/JS URLs of registered preview assets); paths containing `..` or `\` are refused; served from Qt resources.
  - `doc`: only `/img?path=…`; `ResourcePolicy::isAllowed(currentDocumentDir, path)` is checked **again**; denied requests fail with `QWebEngineUrlRequestJob::RequestDenied`. `/link` requests never load (handled as navigation).
- `shell.html` sets `Content-Security-Policy: default-src 'none'; script-src trimark://app; style-src trimark://app; img-src trimark://doc trimark://app; connect-src 'none'; frame-src 'none'; object-src 'none'; base-uri 'none'; form-action 'none'`. `trimark://doc` never appears in `script-src`, `frame-src` or `object-src`, so SVG images load only as passive `<img>`.
- Each `PreviewWidget` creates its own off-the-record `QWebEngineProfile` (`new QWebEngineProfile(this)`, no storage name), installs the scheme handler on it and never uses `QWebEngineProfile::defaultProfile()`.
- `QWebEngineSettings` on that profile: `LocalContentCanAccessRemoteUrls=false`, `LocalContentCanAccessFileUrls=false`, `JavascriptCanOpenWindows=false`, `JavascriptCanAccessClipboard=false`, `PluginsEnabled=false`, `DnsPrefetchEnabled=false`, `HyperlinkAuditingEnabled=false`, `NavigateOnDropEnabled=false`. JavaScript stays on for `preview.js` only (CSP).
- `PreviewPage::acceptNavigationRequest` allows the shell URL exactly once (`isMainFrame`, `url == shellUrl()` exactly, `!shellLoaded_` and type ≠ `NavigationTypeLinkClicked`) ; every other request — including a later request for `shell.html` or an empty `href` — is refused; only requests of type `NavigationTypeLinkClicked` (and new-window requests, below) are passed to `LinkPolicy` — typed, redirected, form, reload and sub-frame navigations are refused silently: `External` → `QDesktopServices::openUrl`; `LocalMarkdown` → `openFileRequested(path)` (fragment ignored in the MVP); `InPage` → `inPageLinkRequested(fragment)`, which `PreviewWidget` turns into a scroll to `user-content-<fragment>` (feature `document-outline`); `Blocked` → ignored. New-window requests (middle-click, `target="_blank"`) arrive via the Qt 6 signal `QWebEnginePage::newWindowRequested(QWebEngineNewWindowRequest&)`: `request.requestedUrl()` goes through the same `LinkPolicy` path and `openIn()` is never called; `createWindow()` additionally returns `nullptr`.
- `PreviewBridge` exposes read-only properties with notify signals only (no `WRITE`, no invokable slots). QWebChannel also exposes inherited `QObject` slots such as `deleteLater()`; this is acceptable because only `preview.js` can run (CSP), and `PreviewWidget` re-creates the bridge if it is destroyed (`QPointer`, `destroyed` handler, re-registration as `trimark`, current state restored; not while `PreviewWidget` itself is being destroyed). This relies on `QWebChannel` connecting the notify signals of a re-registered object with the same name and keeping the client's `channel.objects["trimark"]`; Qt warns "Registered new object after initialization" and that is expected. **Invariant:** every value the bridge sends to the page is a `Q_PROPERTY` with a `NOTIFY` signal, never a plain signal, so the re-created bridge keeps working. A test covers the real path (`deleteLater()` → automatic re-creation through the event loop → further updates reach the DOM).
- Object lifetime: Qt WebEngine requires the profile to outlive its pages. `~PreviewWidget()` detaches the page from the view and deletes the page before the profile (and its scheme handler) is destroyed.
- `PreviewSchemeHandler` serves `trimark://doc/img` only for an **absolute** local path (no `file:` URL, no relative path), checks `ResourcePolicy::isAllowed(currentDocumentDir, path)` and then opens and MIME-checks the **canonical** path (`QFileInfo::canonicalFilePath()`, empty → deny), never the raw query value. URLs are passed on as `QUrl::FullyEncoded`; `trimark://app` requests with a port or user info are refused.

### Layout management

- `LayoutState { LayoutMode mode; std::array<PanelId,3> order; std::map<PanelId,int> sizes; }`. Visible panels for a mode: ExplorerOnly / PreviewOnly / SourceOnly → one; `PreviewSource` → Preview + Source; `All` → three. They are laid out in `order`.
- Sizes are stored **per panel** (not per splitter index), so reordering keeps each panel's width; hidden panels keep their last size.
- Pure functions: `visiblePanels(state)`, `swapPreviewSource(state)` (in `PreviewSource` and `All` it exchanges the positions of Preview and Source in `order`; in PreviewOnly ↔ SourceOnly it switches **only** the mode and leaves `order` unchanged; in ExplorerOnly nothing changes), `withMode(state, mode)`, `defaultLayout()` (mode `All`, order Explorer, Preview, Source, sizes 20 % / 40 % / 40 %), `isValidOrder(order)`.
- `LayoutManager::apply(state)`: for each `PanelId` in `order`, `splitter->insertWidget(i, panel)` (moves existing widgets, never recreates), `setVisible` per mode, then sizes of the visible panels. Before a change it reads `splitter->sizes()` back into `sizes` for the visible panels — but only when at least two panels are visible (a single panel has no split), and scaled so that the visible panels keep their previous sum (`size * oldVisibleSum / capturedSum`). This keeps a manual split between the visible panels while hidden panels keep their stored width exactly; switching 3 → 2 → 3 or 3 → 1 → 3 any number of times restores the original widths (± rounding). Stored sizes are relative weights; `apply` scales them to the splitter width. If any stored `layout/sizes/<panel>` value is invalid, all three fall back to `defaultLayout()` sizes. "Reset Layout" applies `defaultLayout()`.
- `LayoutState` and its pure functions live in `src/core` (no widgets); `LayoutManager` lives in `src/ui` and owns no panels — it only arranges the panel widgets that `MainWindow` owns. The layout actions (Explorer/Preview/Source only, Two Panel, Three Panel) are one exclusive `QActionGroup`, checked according to the current mode.

### Menus, settings and dialogs

- **Reload** re-reads the current document from disk (an explicit reload, unlike re-selecting it in the explorer); disabled when no document is open. With unsaved changes it first asks "Discard unsaved changes and reload?" (Reload / Cancel; default Cancel). `mvp-reader-4-persistence` keeps this rule.
- **Exit and closing the window** with unsaved changes ask "Discard unsaved changes and quit?" (Quit / Cancel; default Cancel) until `mvp-reader-4-persistence` replaces this with save-on-quit and its three-way dialog. Without unsaved changes there is no question.
- **Start-up:** `Application` restores window geometry and maximized state, the layout and the theme preference; it reopens `session/lastFolder` if that directory still exists (no file is reopened). On close, `MainWindow` writes geometry, maximized state, layout (mode, order, per-panel sizes) and the last folder.
- `SettingsManager` (`src/core`) is the only class that touches `QSettings`; it offers typed getters and setters, validates every read (out of range, unknown enum string, an order that is not a permutation → default) and is injected, never global. Its constructor takes the `QSettings` to use, so tests pass their own instance.
- **PreferencesDialog** edits panel order (three combo boxes or a reorderable list that only allows permutations), theme, auto-save delay and preview debounce with range-limited inputs. Changes apply immediately: order → `LayoutManager`, theme → `ThemeManager::setPreference`, debounce → `RenderScheduler::setDebounceInterval`; the auto-save delay is stored now and used by `AutoSaveController` from `mvp-reader-4-persistence`.
- **AboutDialog** shows the versions from `core::BuildInfo` (TriMark from `rz_config.hpp`, Qt from `qVersion()`, cmark-gfm from `cmark_version_string()`) and the content of `resources/licenses/THIRD_PARTY_NOTICES.md` (embedded as a Qt resource, shown read-only).
- **Platform menu roles:** Exit, Preferences and About carry `QAction::QuitRole`, `PreferencesRole` and `AboutRole`. On macOS Qt moves them into the application menu (platform convention, Cmd+Q, Cmd+,); on Linux and Windows they stay in File, Settings and Help as the PRD names them. Tests check the actions (text, shortcut, role, trigger), not their menu on macOS.
- **Extensions menu:** created only if at least one `Command` is registered; one `QAction` per command (text, icon via `IconProvider` if the name is known, shortcut), triggering `Command::trigger`.
- **Icons:** own SVG files under `resources/icons/` (drawn for TriMark, Apache-2.0 like the project, `fill`/`stroke` = `currentColor`); no third-party icon sets.

### Document handling

- `TextCodec::decode(QByteArray) -> std::expected<DecodedText, DecodeError>`: strip a UTF-8 BOM (remember it), decode with `QStringDecoder(Utf8, Flag::Stateless)` and check `hasError()` (an incomplete trailing sequence counts as an error), detect the dominant line ending (default `Lf` for files without line breaks); text is normalised to `\n` in memory. `encode(text, TextFormat)` restores BOM and line endings. Invalid UTF-8 → decoded with replacement characters, `readOnly = true`, warning; the editor is set read-only too.
- `DocumentManager` does all file I/O, encoding and hashing **off the GUI thread** (`QtConcurrent::run` on its own `QThreadPool`, max 1 thread, so saves are serialised), working on immutable snapshots (`path`, `text`, `TextFormat`, `revision`). Results come back via `QFutureWatcher`; a load result for a path that is no longer current is dropped (constitution Architecture rule 4).
- `Document::diskHash` = SHA-256 of the bytes last read from or written to disk.
- `save(SaveMode)` / `saveAs(path)` with `enum class SaveMode { Auto, Explicit, KeepMine }`:
  1. Refused if `readOnly` (returns error, never writes).
  2. Worker: if the file exists, hash it; if the hash differs from `diskHash` and the save is not `KeepMine` authorised for exactly that observed hash, abort with `Conflict` (all modes). If the file no longer exists: `Auto` aborts with `Removed`; `Explicit` (File → Save) and Save As write it (recreating the file).
  3. Write via `QSaveFile`, check `commit()`; on success return the new hash. If only `commit()` fails, repeat steps 1-3 up to three times, 100 ms apart (Windows refuses the replacement while another program has the file open); the hash check runs again before each attempt.
  4. GUI thread: update `diskHash`, clear dirty only if `revision` is still the saved one, **re-add the path to `QFileSystemWatcher`** (the rename replaces the inode). On failure emit `saveFailed(QString)` and keep dirty.
- `QFileSystemWatcher::fileChanged`: re-add the path if it exists again; 100 ms after the first event (later events do not extend the delay, so a program that empties the file before writing causes one report) queue a task on the same 1-thread pool that only returns `{exists, hash}`. The comparison happens in the GUI-thread completion handler against the **current** `diskHash` (a save queued earlier has already completed and updated it, because the pool is serial): equal → own change, ignore; different → `externalChange(hasLocalChanges)`; missing → `fileRemoved()`.
- `MainWindow` resolves an external change: no local changes → reload; local changes → `AutoSaveController::pause()` and **one** conflict dialog at a time (guard flag; further notifications while it is open only update the observed hash) with "Reload from disk" / "Keep my version" / "Cancel" (Cancel is the default and the Escape button: Enter or Escape never discards anything). Cancel keeps the editor content, leaves auto save paused and shows a persistent status-bar note; the next File → Save that hits the conflict offers the dialog again. "Keep my version" saves **immediately**, authorised for the observed disk hash. File removed → status-bar warning, auto save paused, content kept; the user can use Save (recreates the file) or Save As.
- `AutoSaveController`: single-shot `QTimer` restarted on each edit (default 2000 ms, setting `editor/autosaveDelayMs`, 500–60000). It does nothing while paused or read-only.
- **File switch:** if dirty, save first; switch only after a successful save. On failure (error, conflict, removed) ask: "Save As…" / "Discard changes" / "Cancel" (Cancel stays on the current file).
- **Quit:** `MainWindow::closeEvent` — if dirty or a save is in flight: `event->ignore()`, save, and close when the save succeeded; on failure the same three-way dialog. No saving in `aboutToQuit`. This replaces the "Discard unsaved changes and quit?" question of `mvp-reader-3-layout`; the same path serves window close, File → Exit and the macOS application-menu Quit (Cmd+Q).
- **Reload** keeps its rule from `mvp-reader-3-layout`: it is the explicit "discard and re-read" action, so with unsaved changes it asks "Discard unsaved changes and reload?" and never saves first.
- **Opening another file** (explorer, preview link, drop) counts as a file switch: save first, then switch.
- **Save / Save As availability:** both disabled when no document is open; both disabled for a read-only document (its text contains replacement characters, writing it anywhere would lose data). Save is enabled when the document is dirty or its file was removed.
- **Save As:** `QFileDialog::getSaveFileName` starting in the document's directory, filter Markdown (`*.md *.markdown *.mdown`); a name without one of these suffixes gets `.md`. Overwriting an existing file is confirmed by the dialog. After success the document's path, watcher and title switch to the new file; if the new file lies outside the opened root, its directory becomes the new root (as for drops). The format (BOM, line endings) is kept.
- **Auto save resumes** after a successful Save or Save As, after "Reload from disk" and after "Keep my version" has been saved; it stays paused while a conflict dialog is open or the file is removed.
- **Window title:** `<file name>[*] — TriMark` with `setWindowModified(dirty)`; without a document just `TriMark`.
- Dialogs (conflict, three-way, Save As, overwrite confirmation) go through an injectable interface in `MainWindow` (as the confirmation of `mvp-reader-3-layout`), so tests never block on a modal dialog.

#### Save invariants (decided in the review of PR #14)

These rules close races between saves, loads, watcher results and dialogs. They are binding and each has a deterministic test.

1. **A pending switch or quit runs only on a clean document.** When a save completes, `MainWindow` performs the pending open or close only if the document is not dirty and no save is in flight; otherwise it starts the next save (or waits for the one in flight). Text typed while a save runs is never dropped by a switch or quit.
2. **Switch and quit save with `SaveMode::Auto`.** Only File → Save and "Keep my version" use `Explicit`/`KeepMine`. A removed file therefore never gets recreated by a switch or quit; it fails with `Removed` and the three-way dialog is shown.
3. **Every save outcome belongs to one document.** Each loaded document has a document generation (incremented by every successful load and by Save As). A save request captures it; its outcome changes state (`diskHash`, path, dirty, watcher) only if the generation still matches. `saveInFlight` reflects the real pool state: `open()` never clears it. While a load is pending, `DocumentManager` starts no save, and `open()`/reload stop the auto-save timer and drop queued (not yet started) saves. A save already running when the user switches completes to its own file (it was authorised before the switch) and changes nothing else.
4. **Conflicts always pause auto save.** A conflict found by the pre-save check (no watcher event, e.g. network drives) is treated like a watcher-reported external change: auto save pauses and, if no switch or quit is pending, the conflict dialog opens (observed hash recorded, so a later watcher event for the same hash is not reported twice).
5. **One modal dialog at a time.** A single guard covers the conflict, three-way, Save As and confirmation dialogs. Watcher results that arrive while a dialog is open only update the observed hash and are re-evaluated once the action the dialog belongs to is finished, however it ends: right after a cancelled dialog (Save As, Replace, reload confirmation), or after the confirmed action has been started and has reported its result (a confirmed Save As after `saved`/`saveFailed`, a confirmed reload makes the deferred result obsolete): if the path is still current and no load is pending, the change is handled as if it had just arrived (reload when clean, conflict dialog when dirty). Exception: after the user cancelled the conflict dialog, a deferred result with the *same* observed hash is not offered again; only a newer hash is. After every `exec()` the handler checks that the window still exists (`QPointer`) and that the current path is still the one the dialog was about; otherwise it does nothing.
6. **Save As never overwrites without confirmation.** The dialog is configured with `AcceptSave` and default suffix `md`. If the path TriMark finally writes differs from the path the dialog confirmed (suffix appended) and that file exists, TriMark asks "Replace <name>?" (default Cancel) through the dialog interface. Save As to a *different* file does not compare against the old document's `diskHash` (that hash belongs to the source file) and does not read or hash the target; Save As to the *same* file keeps the pre-save check (a conflict aborts and offers the conflict dialog).
7. **Read failure is not deletion.** The watcher task distinguishes `Missing` (no file) from `ReadFailed` (exists but cannot be read, e.g. locked on Windows). Only `Missing` reports `fileRemoved`; `ReadFailed` is re-checked once after 250 ms and otherwise ignored (the pre-save check still protects the file).
8. **Auto save never stalls.** If the auto-save timer fires while a save is in flight, it restarts itself, so changes made during a slow save are saved afterwards.
9. **Paths are compared canonically.** `DocumentManager::open` stores the absolute, cleaned path; "inside the root" and "same file" compare `canonicalFilePath()` (fallback `absoluteFilePath()` for files that do not exist), never an empty canonical path.
10. **A cancelled switch resets the explorer selection** to the current document, so the user can click the same target again.
11. **A pending load owns the window.** While a load is pending, the editor is read-only, and the text of the replaced document is already settled (it was saved, or the user discarded it). Quit and switch therefore save nothing during a load: quit closes, a switch starts the new open (which supersedes the pending load). A pending switch or quit left over from before the load is cleared when the load completes. A save that fails (conflict, removed, error) drops any queued save that is not a Save As, so one failure shows one dialog. Save and Save As are disabled while a load is pending, so `DocumentManager` never has to refuse a user's save silently; every `open()` in `MainWindow` goes through one helper that sets the editor read-only first.
12. **Modal dialogs never outlive their owner unsafely.** Dialog boxes are held through `QPointer` (never `unique_ptr` together with a `QObject` parent); the modal guard is reset only if the window still exists; every caller of a modal helper re-checks its own `QPointer` before touching members.

### Explorer and drag & drop

- `MarkdownFileFilterProxy`: directories always accepted, files accepted if the suffix is `md`/`markdown`/`mdown` compared case-insensitively on every platform; `setRecursiveFilteringEnabled(false)` (no deep traversal, empty folders stay visible); `QFileSystemModel` sorts directories first.
- `ExplorerWidget` opens a file on a single click and on `activated` (Enter, or double-click where the platform activates on double-click); arrow-key navigation alone does not open. `fileActivated` is emitted at most once per user action and not again for the path that is already open; `MainWindow::openFile` ignores a request for the current document (reloading is an explicit action). Model, proxy and view are heap objects owned by the widget (no `QObject` parent on value members).
- Drops are handled by `MainWindow` only: `SourceEditorWidget` refuses URL drops (`canInsertFromMimeData` returns false for URLs) and `PreviewWidget` disables drops on the web view (`setAcceptDrops(false)`, `NavigateOnDropEnabled=false`); both forward to `MainWindow`. `QWebEngineView` renders through an internal child widget (its `focusProxy()`, created lazily) that accepts drops on its own: `PreviewWidget` installs an event filter on the view and on every child widget it gets (`ChildPolished`, when the child is fully constructed) and handles `DragEnter`/`DragMove`/`Drop` there. Tests send real `QDragEnterEvent`/`QDropEvent` to the editor viewport, the preview's focus proxy and the main window. Exactly one local Markdown file is accepted; directories, several files and other files are refused. If the file is outside the opened root, its directory becomes the new root.

### Extension interfaces

```cpp
namespace trimark::ext {
struct RenderInput { QString markdown; QString documentPath; QString rootPath; };
class IMarkdownPreprocessor { public: virtual ~IMarkdownPreprocessor() = default;
  virtual QString id() const = 0; virtual QString process(QString markdown, const RenderInput&) const = 0; };
// Contract (feature document-outline): a pre-processor keeps every line in place;
// removed content is replaced by the same number of empty lines, so outline line numbers stay correct.
class IHtmlPostprocessor { public: virtual ~IHtmlPostprocessor() = default;
  virtual QString id() const = 0; virtual QString process(QString html, const RenderInput&) const = 0; };
struct PreviewAsset { enum class Kind { Css, Script }; Kind kind; QString url; std::optional<Theme> theme; };
class IPreviewAssetProvider { public: virtual ~IPreviewAssetProvider() = default;
  virtual QString id() const = 0; virtual std::vector<PreviewAsset> assets() const = 0; };
struct Command { QString id; QString text; QString iconName; QKeySequence shortcut; std::function<void()> trigger; };
}
```

- Processors must be stateless and thread-safe (`const`), because the pipeline runs on worker threads. Order: registration order. HTML postprocessors run after `MarkdownRenderer`; whatever they emit is still constrained by the CSP and the scheme handler checks.
- `ExtensionRegistry` stores processors and providers as `std::shared_ptr<const …>` and copies those pointers into each immutable `RenderPipeline` snapshot (`std::shared_ptr<const RenderPipeline>`), so a snapshot stays valid on a worker thread even after the registry is destroyed. Registration happens in `Application` at start-up; no dynamic plugin loading in the MVP.
- `MainWindow` turns `Command`s into `QAction`s in an "Extensions" menu. The built-in toolbar/menu actions stay in `MainWindow`.

## Schnittstellen

- Signals (selection): `ExplorerWidget::fileActivated(QString)`, `SourceEditorWidget::textEdited(QString)`, `DocumentManager::{documentLoaded, loadFailed(QString), dirtyChanged(bool), saved, saveFailed(QString), externalChange(bool hasLocalChanges), fileRemoved}`, `RenderScheduler::rendered(RenderResult)`, `ThemeManager::themeChanged(Theme)`, `PreviewPage::{externalLinkRequested(QUrl), openFileRequested(QString)}`.
- JS bridge (`PreviewBridge`, object name `trimark`): read-only properties `html` (`QString`), `styles` and `scripts` (`QStringList`) with the notify signals `contentChanged(QString html)`, `stylesChanged(QStringList cssUrls)`, `scriptsChanged(QStringList scriptUrls)`; plus (feature `preview-polish`) `fontSize` (`int`) and `showFrontmatter` (`bool`) and (feature `document-outline`) `scrollTarget` (`QVariantMap {seq, anchor}`), each with its notify signal; no `WRITE` accessors, no invokable slots (no data flows from page to C++ except navigation requests).
- Shortcuts; where a standard key is empty on a platform, the fallback applies:

| Action | Shortcut |
|---|---|
| Open Folder | `QKeySequence::Open` |
| Save / Save As | `QKeySequence::Save` / `QKeySequence::SaveAs`, fallback Ctrl+Shift+S |
| Reload | `QKeySequence::Refresh`, plus Ctrl+R where Refresh is not already Ctrl+R |
| Exit | `QKeySequence::Quit`, fallback Ctrl+Q |
| Preferences | `QKeySequence::Preferences`, fallback Ctrl+, |
| Explorer / Preview / Source only | Ctrl+1 / Ctrl+2 / Ctrl+3 |
| Two Panel / Three Panel | Ctrl+4 / Ctrl+5 |
| Swap | Ctrl+6 |
| Files / Contents tab | Ctrl+7 / Ctrl+8 |

- Icons: `IconProvider::icon(IconId)` returns a `QIcon` backed by a custom `QIconEngine` that renders `:/icons/<name>.svg` with `QSvgRenderer` at paint time, using the current palette (`currentColor` → `QPalette::WindowText` of the icon mode's colour group, i.e. `Disabled`/`WindowText` for the disabled mode; the colour's alpha is kept, e.g. as `fill-opacity`/painter opacity) and the device pixel ratio; theme changes therefore need no icon re-assignment.
- `QApplication`: application name `TriMark`, organisation name and domain from `rz_config.hpp`.

## Datenmodell

Enums (`enum class`): `PanelId {Explorer, Preview, Source}`, `LayoutMode {ExplorerOnly, PreviewOnly, SourceOnly, PreviewSource, All}`, `ThemePreference {System, Light, Dark}`, `Theme {Light, Dark}`, `LineEnding {Lf, CrLf}`.

`QSettings` keys (organisation name and domain set, application `TriMark`); every read is validated, invalid → default:

| Key | Type | Default |
|---|---|---|
| `settings/version` | int | 1 |
| `window/geometry` | QByteArray (`saveGeometry`) | none |
| `window/maximized` | bool | false |
| `layout/mode` | string (`explorer`, `preview`, `source`, `preview-source`, `all`) | `all` |
| `layout/order` | string list of `explorer`, `preview`, `source` (permutation) | `explorer, preview, source` |
| `layout/sizes/<panel>` | int (pixels) per panel | from `defaultLayout()` |
| `session/lastFolder` | path | none (ignored if missing) |
| `appearance/theme` | `system` / `light` / `dark` | `system` |
| `editor/autosaveDelayMs` | int 500–60000 | 2000 |
| `preview/debounceMs` | int 300–500 | 300 |
| `preview/fontSizePx` | int 12–24 | 15 |
| `preview/frontmatter` | `collapsed` / `hidden` | `collapsed` |
| `explorer/tab` | `files` / `contents` | `files` |

No other persistence; no migrations needed.

**Translations:** source language English. `i18n/trimark_de.ts` is complete (no `type="unfinished"`, no empty translation); `i18n/trimark_en.ts` holds only plural forms where needed. `Application` installs the Qt translator for `QLocale::system()` (`qtbase`) and the TriMark translator from the embedded `.qm` files; an unknown locale falls back to English. A test parses both `.ts` files for unfinished or empty entries and loads the German `.qm` to check a sample of UI strings.

## Testing conventions

Qt Test, one executable per `tests/tst_<name>.cpp`, registered with CTest. Tests run with `QT_QPA_PLATFORM=offscreen`; tests that create a `QWebEngineView` set `QTWEBENGINE_CHROMIUM_FLAGS=--headless --disable-gpu --no-sandbox` through the CTest `ENVIRONMENT` property only — never in the application (Linux CI: under `xvfb-run` if needed) and use their own `PreviewWidget` (own profile), never the default profile. Every test target calls `trimark_set_warnings()`; Qt Test slots are declared with `Q_SLOTS` (because of `QT_NO_KEYWORDS`). Each test function carries `// <feature> AC-<n>: …` in the line directly above it, where `<feature>` is the sdd feature slug (e.g. `mvp-reader-1-core`). Tests never read or write the user's real settings: they pass a `QSettings` on a temporary file (`QTemporaryDir`, `QSettings::IniFormat`) or enable `QStandardPaths::setTestModeEnabled(true)` before anything creates settings. Timing-dependent behaviour is tested with gates (semaphores) and `QTRY_*`, not with sleeps. Page state is queried with a helper that runs `runJavaScript` synchronously (local `QEventLoop` with timeout) and is called **inside** the `QTRY_*` condition, so the query is repeated until it holds.

## Security

- Security rule 1 (untrusted content): safe mode + `tagfilter`; AST URL rewriting; `ResourcePolicy` with lexical UNC rejection before any file-system access, canonical containment and MIME allowlist; CSP; host-syntax scheme with path allowlist; per-widget off-the-record profile; restricted `QWebEngineSettings` incl. DNS prefetch and hyperlink auditing off; no new windows. The page cannot reach the network, `file:` URLs or Qt objects other than the `PreviewBridge` (read-only properties with notify signals).
- Security rule 2 (links): `LinkPolicy` + `PreviewPage::acceptNavigationRequest` (one-time shell load) + `newWindowRequested` + `createWindow`.
- Security rule 3 (secrets): not affected.
- Security rule 4 (licences): `github-markdown-css` (MIT) and statically linked `cmark-gfm` (BSD-2-Clause) are listed with their notices in `resources/licenses/THIRD_PARTY_NOTICES.md`, shown in the About dialog and installed next to `LICENSE`; Qt Svg (LGPLv3, like the rest of Qt). No new third-party library.
- Strict rule 8 (no data loss): `QSaveFile`, pre-save disk-hash check, hash-based self-change detection, watch re-added after each save, single conflict dialog, immediate save on "Keep my version", read-only guard, save-before-switch and save-before-close with a three-way fallback dialog, Save / Save As for removed files.

## Open points

- ADR 0003 (accepted) still names the former `LocalImageUrlRewriter`; this design replaces it with the core AST pass `LocalUrlRewriter` with the same rule. No ADR change needed; rename the reference when ADR 0003 is next superseded.

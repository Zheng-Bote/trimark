---
status: active
release: "0.4.0"
---
<!--
Gliederung: arc42-Template 9.1, © Dr. Peter Hruschka, Dr. Gernot Starke und Mitwirkende, https://arc42.org
Lizenz: Creative Commons Attribution-ShareAlike 4.0 International (CC BY-SA 4.0), https://creativecommons.org/licenses/by-sa/4.0/
Geändert: deutsche Übersetzung der Gliederung, Hilfetexte gekürzt (SDD Studio, ADR 0006). Der Inhalt, den das Projekt einträgt, gehört dem Projekt.
-->

# Architekturdokumentation — TriMark

Gliederung nach dem [arc42](https://arc42.org)-Template 9.1 (© Dr. Peter Hruschka, Dr. Gernot Starke und Mitwirkende), lizenziert unter [CC BY-SA 4.0](https://creativecommons.org/licenses/by-sa/4.0/); deutsche Fassung der Gliederung. `release:` im Kopf nennt den Stand, den diese Seite beschreibt. Content in English, like the rest of the project's architecture documents. Diagrams are D2 and Structurizr sources under [`docs/architecture/`](architecture/README.md); the SVGs are rendered from them.

# Einführung und Ziele {#section-introduction-and-goals}

## Aufgabenstellung {#_requirements_overview}

TriMark is a cross-platform desktop Markdown reader and editor for documentation folders. It opens a folder, lists its Markdown files in an explorer, renders the selected file as GitHub-Flavored Markdown (GFM) in a live preview and lets the user edit the source. Version 0.1.0 delivered the MVP as four features; version 0.2.0 added preview polish and a document outline; version 0.3.0 added custom colours per panel, app-wide appearance and editor font size, creating and trashing Markdown files, a dedicated application icon, verified builds on Linux, macOS and Windows 11, and initial binary packaging (Linux AppImage and Windows setup installer); version 0.4.0 adds self-contained macOS release DMG packaging (`macos-dmg`, ADR 0004):

| Feature | Release | Scope | PRD |
|---|---|---|---|
| `mvp-reader-1-core` | 0.1.0 | open folder and file, decode UTF-8, render GFM, explorer, source editor | [PRD](archive/prd/mvp-reader-1-core.md) |
| `mvp-reader-2-preview` | 0.1.0 | secure web preview, local images, links, light/dark GitHub theme | [PRD](archive/prd/mvp-reader-2-preview.md) |
| `mvp-reader-3-layout` | 0.1.0 | panel layouts, menus, toolbar, preferences, session restore | [PRD](archive/prd/mvp-reader-3-layout.md) |
| `mvp-reader-4-persistence` | 0.1.0 | auto save, Save/Save As, file watching and conflicts, drag & drop, German UI | [PRD](archive/prd/mvp-reader-4-persistence.md) |
| `preview-polish` | 0.2.0 | YAML front matter block, preview typography and font size preference, theme-matched page background | [PRD](archive/prd/preview-polish.md) |
| `document-outline` | 0.2.0 | Files/Contents tabs in the Explorer panel, live heading tree from the cmark-gfm AST, stable heading anchors and in-page links | [PRD](archive/prd/document-outline.md) |
| `custom-colours` | 0.3.0 | custom background and text colours per panel (preview and source editor), contrast-checked derived palettes, contrast hint | [PRD](archive/prd/custom-colours.md) |
| `appearance` | 0.3.0 | app-wide Light/Dark/System colour scheme (with fallback palette), source editor font size preference (8–32 pt) | [PRD](archive/prd/appearance.md) |
| `file-creation` | 0.3.0 | File → New Markdown File… (Ctrl+N) in the folder selected in the Explorer with name rules and no overwriting, permanent version in the status bar | [PRD](archive/prd/file-creation.md) |
| `new-file-access` | 0.3.0 | New Markdown File as the first toolbar button and in the Explorer context menu (clicked folder, folder of a clicked file, or the opened root) | [PRD](archive/prd/new-file-access.md) |
| `file-deletion` | 0.3.0 | "Move to Trash" in the Explorer context menu of a file, confirmation naming the file and its unsaved changes, move to the system trash, closing the open document | [PRD](archive/prd/file-deletion.md) |
| `app-icon` | 0.3.0 | one SVG master of the application icon plus the generated macOS bundle icon, the Windows executable icon and the window icon sizes | [PRD](archive/prd/app-icon.md) |
| `macos-dmg` | 0.4.0 | one script builds a self-contained, ad-hoc signed macOS release DMG with `macdeployqt` (optional Developer ID and notarization options exist but are not pursued) | [PRD](archive/prd/macos-dmg.md) |
| `open-with` | unreleased | "Open with TriMark" from Finder, Dolphin and command line; single running instance per user over a local socket; macOS `Info.plist` and Linux `packaging/linux/trimark.desktop` registrations (ADR 0005) | [PRD](archive/prd/open-with.md) |
| `windows-installer` | unreleased | unified `packaging/<platform>/` layout (`packaging/linux/`, `packaging/macos/`, `packaging/windows/`) and CMake-generated Inno Setup 6.3 or later Windows installer (`windows-installer` target, `TriMark-<version>-windows-x64-setup.exe`) with "Open with" registry entries (ADR 0006) | [PRD](archive/prd/windows-installer.md) |
| `update-check` | unreleased | asynchronous background check against the GitHub REST API at most once per 24 h after start, status-bar entry ("Version X.Y.Z available") opening the fixed latest-release URL, opt-out preference "Check for updates at start" (ADR 0007) | [PRD](archive/prd/update-check.md) |

The durable rules are in the [constitution](../constitution.md); the shared design of the MVP features is [`notes/mvp-reader-architecture.md`](notes/mvp-reader-architecture.md), extended by the archived Tech Specs for [`preview-polish`](archive/design/preview-polish.md), [`document-outline`](archive/design/document-outline.md), [`custom-colours`](archive/design/custom-colours.md), [`appearance`](archive/design/appearance.md), [`file-creation`](archive/design/file-creation.md), [`new-file-access`](archive/design/new-file-access.md), [`file-deletion`](archive/design/file-deletion.md), [`app-icon`](archive/design/app-icon.md) and [`macos-dmg`](archive/design/macos-dmg.md).

## Qualitätsziele {#_quality_goals}

| Priority | Goal | Meaning for TriMark |
|---|---|---|
| 1 | **No data loss** | Saving is atomic; a file changed by another program is never overwritten silently; text typed during a save, load, switch or quit is never dropped (constitution, strict rule 8). |
| 2 | **Safe preview** | Rendered Markdown is untrusted: no remote loads, no file access beyond the document's directory, no JavaScript access to Qt objects beyond read-only properties (constitution, security 1–2). |
| 3 | **Responsiveness** | Disk I/O, hashing and rendering never block the GUI thread (constitution, architecture 4). |
| 4 | **GitHub fidelity** | The preview looks like GitHub: cmark-gfm and github-markdown-css (ADR 0002). |
| 5 | **Extensibility** | Syntax highlighting, Mermaid, frontmatter templates or MCP are added through extension interfaces, not by editing the main window (constitution, architecture 3). |

## Stakeholder {#_stakeholders}

| Role | Expectation |
|---|---|
| Writers and readers of Markdown documentation | Fast, faithful preview; edits never lost; works on Linux, macOS and Windows. |
| Owner / maintainer | Clear layering, decisions recorded as ADRs, sdd gates green. |
| Extension authors (later) | Stable interfaces for render stages, preview assets and commands. |
| Contributors (human and agents) | Rules in the constitution and `AGENTS.md`; every acceptance criterion has a named Qt Test. |

# Randbedingungen {#section-architecture-constraints}

- **Language and toolkit:** C++23, Qt 6 (≥ 6.10, developed on 6.12.1) with Widgets, WebEngine, WebChannel, Concurrent, Svg, Network (composition root only in production; tests link it too, ADR 0005, ADR 0007), LinguistTools, Test; CMake ≥ 3.28 (ADR 0002, ADR 0003, ADR 0005, ADR 0007).
- **Platforms:** Linux (GCC), macOS (Apple Clang), Windows (MSVC; MinGW is excluded because Qt WebEngine needs MSVC), warning-free with the project's flags.
- **Licences:** permissive dependencies only; Qt under LGPLv3, linked dynamically; TriMark itself under Apache-2.0.
- **Dependencies:** Conan first, FetchContent at a pinned tag only when ConanCenter lacks a recipe (cmark-gfm); every new dependency needs an ADR.
- **Process:** Spec-Driven Development with `sdd`: PRD → Tech Spec → Plan → tests per criterion; issue → branch → pull request; the human merges and decides ADRs.
- **Code rules:** no global mutable state or singletons, `tr()` for every visible string, SPDX header and Doxygen comment in every file.

# Kontextabgrenzung {#section-context-and-scope}

## Fachlicher Kontext {#_business_context}

![System context (D2)](architecture/00-system-context.svg)

- The only person is the desktop user; TriMark has no server, account or telemetry service. By default (opt-out in Preferences) it sends one optional, unauthenticated outgoing HTTPS request at most once a day to the GitHub REST API to check for a newer release (ADR 0007).
- Documents and their images live in the local file system. TriMark reads them, creates new Markdown files without overwriting existing ones, writes edits atomically, watches the open file for changes by other programs and moves files to the system trash on explicit request.
- Settings (layout, theme, session, preferences) go to the platform's settings store through `QSettings`. Nothing else is persisted.
- External links leave TriMark: they are handed to the system browser and never opened inside the preview (the same applies to the status-bar update notice, which opens the fixed GitHub latest-release page).
- Remote web resources remain deliberately outside the preview: the preview never loads them (CSP and link policy, ADR 0002).

The same context as a C4 system context view (Structurizr); it adds the technology of each relationship:

![System context (C4)](architecture/structurizr/SystemContext.svg)

![C4 legend](architecture/structurizr/SystemContext-key.svg)

## Technischer Kontext {#_technical_context}

| Partner | Channel | Implemented by |
|---|---|---|
| User | Qt Widgets GUI, keyboard shortcuts, drag & drop of one Markdown file | `MainWindow`, panels in `src/widgets` |
| Local file system | `QFile` reads, `QIODevice::NewOnly` creation, `QSaveFile` atomic writes, `QFile::moveToTrash`, `QFileSystemWatcher`, SHA-256 hashes | `DocumentManager`, `TextCodec`, `FileCreation`, `FileTrash` |
| Settings store | `QSettings` (plist, registry, INI) | `SettingsManager` (the only QSettings user) |
| System browser | `QDesktopServices::openUrl` for `http`, `https`, `mailto` and the fixed latest-release URL | `PreviewPage`, `LinkPolicy`, `MainWindow` |
| Operating system | colour scheme (`QStyleHints::colorScheme` / `setColorScheme`), locale (`QLocale::system`), file-change events | `ThemeManager`, `ApplicationAppearance`, `MainWindow`, `Application`, `DocumentManager` |
| File manager / second start | command-line file paths (`TriMark <file>`), macOS `QFileOpenEvent`, per-user local socket (`QLocalServer`/`QLocalSocket`) | `main.cpp`, `app::OpenRequest`, `app::SingleInstance`, `Application`, `MainWindow` |
| GitHub REST API (optional, opt-out) | one unauthenticated outgoing HTTPS `GET https://api.github.com/repos/Zheng-Bote/trimark/releases/latest` at most once per 24 h (`Accept: application/vnd.github+json`, `User-Agent: TriMark/<version>`, 10 s timeout, HTTPS-only redirects, 256 KiB cap, no cookies/tokens; ADR 0007) | `app::UpdateChecker`, `core::UpdateInfo`, `Application` |

# Lösungsstrategie {#section-solution-strategy}

| Goal | Approach |
|---|---|
| No data loss | One serial document thread; every save re-hashes the file and compares it with the hash last read or written; `QSaveFile`; explicit save modes (`Auto`, `Explicit`, `KeepMine`); twelve save invariants with one test each ([shared design, "Save invariants"](notes/mvp-reader-architecture.md)); new files use `QIODevice::NewOnly` (never overwrite) and deletion uses `QFile::moveToTrash` only (never permanent delete). |
| Safe preview | Page shell loaded once from `trimark://app`; content replaced through a read-only `QWebChannel` bridge; strict CSP; off-the-record profile per preview; only the document's directory is readable, only images (ADR 0002, ADR 0003). |
| Responsiveness | Rendering on a `QtConcurrent` pool with debounce and newest-result delivery; document I/O on its own one-thread pool; results applied on the GUI thread via `QFutureWatcher`; optional update check runs asynchronously off the GUI thread via `QNetworkAccessManager` (ADR 0007). |
| GitHub fidelity | cmark-gfm 0.29.0.gfm.13 with the GitHub extensions; vendored github-markdown-css 5.9.0 in light and dark, complemented by `preview.css` (centred 860 px column, adjustable base font size) and per-theme `trimark-page-{light,dark}.css` (canvas colour, scrollbar colour scheme, no white frame). |
| Extensibility | `ExtensionRegistry` with Markdown pre-processors, HTML post-processors, preview asset providers and commands; built-in `GithubThemeAssets` and `FrontmatterExtension` exercise the asset, pre-processor and post-processor interfaces. |
| Testability | `core` has no Widgets or WebEngine dependency; dialogs go through injectable handlers; tests use temporary settings and deterministic gates instead of sleeps. |

# Bausteinsicht {#section-building-block-view}

## Whitebox Gesamtsystem {#_whitebox_overall_system}

![Building blocks](architecture/01-building-blocks.svg)

- Six CMake targets: five static libraries (`trimark_core`, `trimark_extensions`, `trimark_widgets`, `trimark_ui`, `trimark_app`) and the `TriMark` executable, which links `trimark_app`.
- Dependencies run one way: `app` → `ui` → `widgets` → `core`, `ui` → `core`, `extensions` → `core` (constitution, architecture 1). `core` includes neither Qt Widgets nor Qt WebEngine and is unit-testable without a GUI.
- `core` owns documents (`DocumentManager`, `TextCodec`, `AutoSaveController`), rendering and outline (`RenderScheduler`, `RenderPipeline`, `MarkdownRenderer`, `Outline`), the security policies and file operations (`FileCreation`, `FileTrash`), release-check parsing and schedule (`UpdateInfo`), settings, layout state and pure colour logic (`ColourScheme`), and the extension interfaces.
- `extensions` owns the built-in extensions using only the extension interfaces in `core`: `GithubThemeAssets` (vendored `github-markdown-css` plus `trimark-page-{light,dark}.css`) and `FrontmatterExtension` (stateless pre- and post-processor for YAML front matter).
- `widgets` owns the three panels: `SidePanelWidget` (Explorer panel with "Files" = `ExplorerWidget` and "Contents" = `OutlineWidget`), `PreviewWidget` (with its web-specific classes `PreviewPage`, `PreviewBridge`, `PreviewSchemeHandler`) and `SourceEditorWidget`.
- `ui` owns the main window, the layout manager, application-wide appearance (`ApplicationAppearance`), dialogs and icons; `app` wires everything together, registers built-in extensions and installs the translators.
- Each target owns its Qt resources: GitHub and page CSS in `extensions`, the preview shell, script and `preview.css` in `widgets`, toolbar and application icons and third-party notices in `ui`, compiled translations (`.qm`) in `app`.
- `trimark_app` is the only production target that links `Qt6::Network` (privately, ADR 0005 and ADR 0007; tests link it too): it owns `app::OpenRequest` (pure QtCore command-line parsing and `trimark-open/1` protocol), `app::SingleInstance` (`QLocalServer`/`QLocalSocket` single-instance channel, ADR 0005) and `app::UpdateChecker` (asynchronous `QNetworkAccessManager` release check against the GitHub REST API, ADR 0007); `core`, `widgets`, `extensions` and `ui` stay free of Qt Network.

## Ebene 2 {#_level_2}

| Block | Responsibility | Key interfaces |
|---|---|---|
| `DocumentManager` | load, save, Save As, watch, close; owns `diskHash`, revision and document generation; `close` refuses while a save or load runs and makes every late outcome stale | `open`, `save(SaveMode)`, `saveAs`, `close`; signals `documentLoaded`, `loadFailed`, `saved`, `saveConflict`, `saveFailed`, `externalChange`, `fileRemoved`, `documentClosed` |
| `RenderScheduler` | debounced, off-thread rendering; drops outdated results | `requestRender`, signal `rendered(RenderResult)` |
| `RenderPipeline`, `MarkdownRenderer`, `Outline` | pre-processors → `MarkdownRenderer` (cmark-gfm, `LocalUrlRewriter`, single-pass AST outline extraction and anchor insertion) → post-processors; `headingSlug` creates unique `user-content-<slug>` anchors (lower-case, letters/digits/`-`/`_` kept, spaces to hyphens, empty → `heading`, duplicates `-1`, `-2`, … skipping already-used ids) | `render(RenderInput)` returning `RenderResult { html, outline, documentPath, rootPath }` |
| `FrontmatterExtension` | stateless `Preprocessor` (`IMarkdownPreprocessor`) and `Postprocessor` (`IHtmlPostprocessor`) for leading `---` … `---`/`...` YAML blocks; pre-processor replaces the block with the same number of empty lines so outline line numbers stay accurate; post-processor re-runs `splitFrontmatter` on `RenderInput.markdown` and prepends a collapsed, HTML-escaped `<details class="trimark-frontmatter">` block (table of simple `key: value` pairs, remaining lines verbatim in `<pre>`) | `preprocessor()`, `postprocessor()`, `splitFrontmatter`, `frontmatterHtml` |
| Policies | `PathGuard` (lexical path checks), `ResourcePolicy` (images in the document's directory), `LinkPolicy` (External / LocalMarkdown / InPage / Blocked), `PreviewUrl` (`trimark://doc` format) | pure functions, unit-tested |
| `FileCreation` | name rules and creation of a new Markdown file (QtCore only): `newMarkdownFilePath` appends `.md` unless the name ends in `.md`/`.markdown` (case-insensitive), rejects empty or whitespace-only names, `.`/`..`, `/ \ : * ? " < > \|` and control characters, an empty stem and Windows reserved device names (`CON`, `PRN`, `AUX`, `NUL`, `COM1`–`COM9`, `LPT1`–`LPT9`) on every platform, and checks component-wise on canonical paths that the result lies inside the opened folder; `createEmptyFile` opens with `QIODevice::NewOnly`, so an existing file is never truncated, even under a race | `newMarkdownFilePath` → `std::expected<QString, NewFileError>`, `createEmptyFile` → `std::expected<void, CreateFailure>`; `NewFileError` = `EmptyName`, `InvalidName`, `OutsideRoot`, `AlreadyExists`, `IoError` |
| `FileTrash` | moves one file of the opened folder to the system trash (QtCore only): lexical `PathGuard` rejection and absolute-path requirement before any file-system access, then a canonical containment check against the opened folder and "regular file or symlink" (a symlink is moved itself, never its target); `QFile::moveToTrash` only, so a file is never deleted permanently and a platform without a trash reports a failure | `moveFileToTrash(root, path)` → `std::expected<void, QString>` (system message or reason) |
| `ColourScheme` | pure colour logic (`Qt6::Gui` `QColor` only): strict opaque `#RRGGBB` parsing (`parseHexColour`) and lower-case formatting (`toHex`), WCAG 2.x relative luminance / `contrastRatio` / `isDark` (< 0.18), linear sRGB `mix`, 8-bit RGB quantised `ensureContrast` (HSL lightness steps away from `against` with black/white fallback, guaranteeing contrast on the published 8-bit `#rrggbb` bytes), `derivePreviewPalette` (links ≥ 4.5:1, code background/text ≥ 4.5:1, borders ≥ 1.5:1, muted ≥ 4.5:1, `scheme` `light`\|`dark`), `deriveEditorPalette` (selection background and ≥ 4.5:1 selection text) and `defaultPreviewColours(Theme)` (`#ffffff`/`#1f2328` light, `#0d1117`/`#f0f6fc` dark) | `CustomColours`, `ColourTarget`, `PreviewPalette`, `EditorPalette`, `parseHexColour`, `toHex`, `contrastRatio`, `isDark`, `mix`, `ensureContrast`, `derivePreviewPalette`, `deriveEditorPalette`, `defaultPreviewColours` |
| `SettingsManager`, `LayoutState` | typed settings with validation and versioning (`colours/*`, `editor/fontSizePt`, `preview/fontSizePx`, `preview/frontmatter`, `explorer/tab`, `updates/*`, layout, theme, auto-save, debounce, session); invalid colour strings count as unset and unset colours remove their keys; invalid `editor/fontSizePt` values fall back to `0` (platform default) and setting `<= 0` removes the key; invalid `updates/lastCheck` or `updates/latestVersion` values fall back to invalid/null; the panel layout as data | injected `QSettings`, `layout()`, `setLayout()`, `previewFontSize()`, `editorFontSize()`, `setEditorFontSize(int)`, `frontmatterDisplay()`, `sidePanelTab()`, `customColours(ColourTarget)`, `setCustomColours(ColourTarget, CustomColours)`, `checkForUpdates()`, `lastUpdateCheck()`, `latestKnownVersion()` |
| `UpdateInfo` | pure QtCore release-version parsing and schedule in `trimark_core` (ADR 0007): constants `kLatestReleaseApiUrl`, `kLatestReleasePageUrl`, `kMaxReleaseResponseBytes` (256 KiB) and `kUpdateCheckInterval` (24 h); strict `parseReleaseVersion` (`v?x.y.z`, no leading zeros, ≤ 6 digits per part, no suffixes), `latestReleaseVersion` (size limit, JSON object, rejects `draft`/`prerelease`, parses `tag_name`), `isNewerVersion` (`QVersionNumber`), and `isUpdateCheckDue` (unset, ≥ 24 h ago, or timestamp in the future) | `parseReleaseVersion`, `latestReleaseVersion`, `isNewerVersion`, `isUpdateCheckDue` |
| `ExtensionRegistry` | collects extensions and builds the immutable pipeline | `register…`, `createPipeline()` |
| `SidePanelWidget`, `OutlineWidget` | `SidePanelWidget` hosts `ExplorerWidget` ("Files") and `OutlineWidget` ("Contents") in a `QTabWidget` inside the Explorer layout slot; `ExplorerWidget` reports the current entry (`selectedPath()`) and selects a path with `setActivePath`, also one the `QFileSystemModel` has not loaded yet (kept as pending and selected on `directoryLoaded`/`rowsInserted`; any user selection, activation or a new folder drops it); `clearActivePath()` deselects after a closed document without announcing a click; it also resolves the target folder of a right click (`folderAt`: the clicked folder, the folder of a clicked file, or the opened root) and builds the context menu (`createContextMenu`): "New Markdown File…" (`newFileRequested(folder)`) and, for a file row only, "Move to Trash" behind a separator (`trashRequested(path)`, path captured at build time; the widget moves no file itself); `OutlineWidget` shows H1–H6 headings in a plain-text `QTreeWidget` with placeholders ("No document open" / "No headings"), skips rebuilds on equal outlines and preserves selection (by anchor) and scroll position | `setCurrentTab`, `currentTabChanged`; `setActivePath`, `clearActivePath`, `setOutline`, `showNoDocument`, `headingActivated(OutlineEntry)` |
| `PreviewWidget` | web view, own profile, scheme handler, read-only `PreviewBridge` (incl. `colours` property carrying validated `#rrggbb` values + `scheme`, empty for theme defaults), `PreviewPage` (incl. `inPageLinkRequested`), theme- or custom-matched `setBackgroundColor` (from `core::defaultPreviewColours(theme)` or custom background), drop forwarding | `setContent`, `applyTheme`, `setCustomColours`, `setFontSize`, `setShowFrontmatter`, `scrollToAnchor` |
| `SourceEditorWidget` | plain-text editor (`QPlainTextEdit`, `NoWrap`), emits `textEdited` only for user edits, forwards URL drops; sets the editor font size (`setFontSize(int)` / `fontSize()`), resolving the effective point size (`font.pointSize()` if positive, else `QFontInfo(font).pointSize()` for pixel-defined fonts), clamping positive sizes to 8–32 pt (`kEditorFontSizeMin`..`kEditorFontSizeMax`), restoring the effective point size of `QFontDatabase::systemFont(QFontDatabase::FixedFont)` for `<= 0` and preserving the cursor and vertical scroll position; applies `CustomColours` to `QPalette::Base`, `Text`, `Highlight`, `HighlightedText` (Active and Inactive) or clears with `QPalette()` to inherit again; derives `defaultPalette()` on every call from `QApplication::palette(editor_)` (never captured) and overrides `changeEvent` (`QEvent::PaletteChange`) to re-apply active custom colours on theme or system light/dark switches | `setText`, `revealLine(int)`, `setFontSize(int)`, `fontSize()`, `setCustomColours`, `defaultPalette()`, `textEdited`, `urlsDropped` |
| `ApplicationAppearance` | applies `ThemePreference` app-wide via `QStyleHints::setColorScheme` (`Light`/`Dark`) or `unsetColorScheme` (`System`); if a forced scheme is ignored (`colorScheme() != requested`), builds a complete `fallbackPalette(Theme)` covering every colour role `0..QPalette::NColorRoles - 1` (skipping `NoRole`) across `Active`, `Inactive` and `Disabled` (with a neutral default for roles added in future Qt versions) and installs it via `QApplication::setPalette`; stores the post-install `QApplication::palette()` as the dynamic application property `trimarkFallbackPalette` and removes it (`QApplication::setPalette(QPalette())`) on `System` or when the platform honours a forced scheme, only if the current palette still equals the stored property (leaving third-party palettes untouched) and clearing the property afterwards | `applyColourScheme(core::ThemePreference)`, `fallbackPalette(core::Theme)` |
| `MainWindow` | applies the stored colour scheme via `ApplicationAppearance` before panels are created and re-applies on `QStyleHints::colorSchemeChanged` while a forced scheme (`Light`/`Dark`) is active (re-entrancy guarded by `applyingColourScheme_`); actions and menus (incl. View → Files `Ctrl+7` / Contents `Ctrl+8`), outline activation wiring, `PreferencesDialog` wiring (applying `ApplicationAppearance` before `ThemeManager::setPreference`, updating both preview and editor colour defaults on live theme switches, `editorFontSizeChanged`, `customColoursChanged`, `checkForUpdatesChanged`), File → New Markdown File… and its first toolbar button (`newFileAction` with `IconId::NewFile`, `QKeySequence::New`, enabled while a folder is open); `createNewMarkdownFileIn(folder)` shared by the action (target folder from the Explorer selection) and `ExplorerWidget::newFileRequested` (clicked folder), ignoring a folder that is no longer inside the root; name loop through the injectable `NewFileNameHandler`; opens and selects the new file; "Move to Trash" from the Explorer (`moveFileToTrash`): refuses while the open document is saved or loaded, asks through the injectable `TrashConfirmationHandler` (Cancel default), re-checks the captured root and document after the dialog, moves through the injectable `TrashFunction` (default `core::moveFileToTrash`), closes the open document through `DocumentManager::close()` and shows one shared no-document state (`showNoDocumentState`: empty editor/preview/outline, editor read-only, Save/Save As/Reload disabled, title `TriMark`), also used before the first file is opened; a render result updates the preview only for the document it was requested for; permanent `updateButton` (flat `QToolButton`, `Qt::StrongFocus`, hidden by default, `setAvailableUpdate`, opens fixed `kLatestReleasePageUrl` via injectable `UrlOpener`, ADR 0007) next to `versionLabel` in the status bar, file switch and quit orchestration, conflict and save-failure dialogs, drops | injectable dialog and URL handlers for tests (`setNewFileNameHandler`, `setTrashConfirmationHandler`, `setTrashFunction`, `setUrlOpener`), `setAvailableUpdate`, signal `checkForUpdatesChanged(bool)` |
| `IconProvider` | Bundled SVG toolbar and menu icons rendered with the current palette at paint time (`currentColor` substituted per mode, disabled colour keeps its alpha) and the application icon: `applicationIcon()` builds one `QIcon` from the committed PNG sizes 16–512 px under `:/app-icon/`, which `app::Application` sets as the window icon before the main window exists (feature `app-icon`) | `icon(IconId)`, `applicationIcon()`, `iconName(IconId)`, `iconIdFromName(QString)` |
| `app::OpenRequest` | Pure QtCore helpers in `trimark_app` for external open requests (ADR 0005): extracts positional command-line file paths (`filePathsFromArguments`: skips `argv[0]` and `-` options, resolves relative paths against the working directory without touching the file system) and encodes/decodes the single-instance message (`trimark-open/1`, UTF-8, trailing newline required, ≤ 64 KiB; `encodeOpenMessage` returns `std::nullopt` on paths containing `\n` or `\0` or messages > 64 KiB, and `decodeOpenMessage` rejects oversized, truncated, non-UTF-8, NUL-containing or wrong-magic input) | `kMaxOpenMessageBytes`, `filePathsFromArguments`, `encodeOpenMessage`, `decodeOpenMessage` |
| `app::SingleInstance` | Single-instance channel in `trimark_app` using `Qt6::Network` (local socket only; ADR 0005 — ADR 0007 adds `app::UpdateChecker` in the same target): derives a per-user server name (`trimark-` + 16 hex chars of SHA-256 over `organizationDomain/applicationName/user`), placing the socket in `QStandardPaths::RuntimeLocation` on Linux (usually `/run/user/<uid>`, mode `0700`, never `/tmp`), the per-user `$TMPDIR` on macOS, or a named pipe on Windows; `forwardToRunning` refuses unsendable messages (so that start opens the file itself instead of exiting) or forwards valid paths and exits before any window exists; `listen` takes a `QLockFile` next to the socket (2 s wait, 10 s stale time) to serialise concurrent starts, probes the name with a 200 ms connect so a live instance keeps its socket while the new process runs without the channel, removes only an unanswered crash-leftover socket and listens with `UserAccessOption`; reads clients asynchronously on the GUI thread (64 KiB cap; a stalled client is aborted and released after 2 s independent of `disconnected()`) and emits `openRequested` | `defaultServerName()`, `forwardToRunning(paths, timeoutMs)`, `listen()`, `isListening()`, signal `openRequested(QStringList)` |
| `app::UpdateChecker` | Asynchronous release check in `trimark_app` using `QNetworkAccessManager` (`Qt6::Network`, ADR 0007): sends one unauthenticated HTTPS GET with `Accept: application/vnd.github+json` and `User-Agent: TriMark/<version>`, 10 s transfer timeout, `NoLessSafeRedirectPolicy`, manual cookie attributes (no cookies), and a 256 KiB read cap in `readyRead`; parses with `core::latestReleaseVersion`, logs every failure at info level (`trimark.update`) and emits `finished(std::optional<QVersionNumber>)` (`nullopt` on any error); ignores a second `start()` while running and aborts an in-flight reply in its destructor without emitting `finished()` | `start()`, `isRunning()`, `setUrl(QUrl)`, `setTimeoutMs(int)`, signal `finished(std::optional<QVersionNumber>)` |
| `app::Application` (open-with & update-check wiring) | Installs an event filter on `QCoreApplication` to route macOS `QEvent::FileOpen` into `openFiles(QStringList)` (also connected to `SingleInstance::openRequested` and called from `main.cpp` after `show()`); delegates to `MainWindow::openExternalFiles` (validated via `canOpenExternally`, shared with drag and drop, opening through `requestOpenFile(path, true)`) and `MainWindow::bringToFront`; owns `app::UpdateChecker` and exposes `startUpdateCheck(now)` (scheduled from `main.cpp` via `QTimer::singleShot(0, …)` so tests never reach the network) and reacts to `MainWindow::checkForUpdatesChanged` | `openFiles(QStringList)`, `startUpdateCheck(QDateTime)`, `updateChecker()`, `MainWindow::openExternalFiles`, `MainWindow::canOpenExternally`, `MainWindow::bringToFront` |

## Ebene 3 {#_level_3}

Not needed for 0.4.0; the classes of level 2 are documented in their headers (Doxygen).

# Laufzeitsicht {#section-runtime-view}

## Editing and live preview

![Render flow](architecture/02-render-flow.svg)

- Each edit restarts the debounce timer (default 300 ms, setting `preview/debounceMs`); only then is a render task started with an immutable snapshot of text, document path and root.
- The pipeline runs on the render pool: pre-processors (`FrontmatterExtension::Preprocessor` replaces a leading YAML front matter block with the same number of empty lines so body line numbers stay unchanged), cmark-gfm (raw HTML omitted because `CMARK_OPT_UNSAFE` is not set), `LocalUrlRewriter` (local images and links become `trimark://doc/...` URLs), a single AST walk that collects H1–H6 headings into `Outline` and inserts `<a id="user-content-<slug>" class="trimark-anchor" aria-hidden="true"></a>` as the first child of each heading (`CMARK_NODE_CUSTOM_INLINE`), and post-processors (`FrontmatterExtension::Postprocessor` prepends the escaped `<details>` block).
- Results that are older than the latest request are dropped; the newest `RenderResult` updates `PreviewBridge.html` and `OutlineWidget::setOutline(result.outline)` on the GUI thread.
- `preview.js` replaces the page body through `QWebChannel`; the page is never reloaded, so scroll position and scripts survive (ADR 0002).
- Images are fetched by the page from `trimark://doc/img/...`; `PreviewSchemeHandler` checks each request with `ResourcePolicy` and denies everything else.

## Navigating via outline and in-page links

- Activating an entry in `OutlineWidget` (click or Return/Enter) emits `headingActivated(OutlineEntry)` once per action on every platform style; `MainWindow` calls `PreviewWidget::scrollToAnchor(entry.anchor)` and `SourceEditorWidget::revealLine(entry.line)`.
- `PreviewWidget::scrollToAnchor` increments `scrollSeq_` and publishes `{seq, anchor}` on the read-only `PreviewBridge.scrollTarget` property. On connect (or after bridge re-creation), `preview.js` records the current `seq` without scrolling; on `scrollTargetChanged` with a new `seq`, it looks up the anchor via `document.getElementById` (with a lower-case fallback) and calls `scrollIntoView({block: 'start'})`.
- `SourceEditorWidget::revealLine` clamps the 1-based line, places the cursor at the start of that block without selection or stealing focus, and sets the vertical scrollbar to `block.firstLineNumber()`, so keyboard focus stays in the outline.
- In-page links (`[text](#slug)`) clicked in the preview never trigger page navigation: `PreviewPage` refuses navigation and emits `inPageLinkRequested(fragment)` (percent-decoded), which `PreviewWidget` forwards to `scrollToAnchor("user-content-" + fragment)`. An unknown anchor is a no-op.

## Creating a new Markdown file

- File → New Markdown File…, its toolbar button and the Explorer context menu determine the target folder: the folder selected or clicked in the Explorer (a clicked file contributes its folder), or the opened root when nothing is selected or the click hits no entry.
- `MainWindow` asks for the name through `NewFileNameHandler` (default `QInputDialog`) and validates it with `core::newMarkdownFilePath`; an empty or invalid name, a path outside the root or an existing file shows the reason and asks again; cancel changes nothing.
- `core::createEmptyFile` creates the file with `QIODevice::NewOnly`; a file-system error ends the flow with the system message in the status bar.
- The new file is opened through the normal file switch (`openFile`), so a dirty previous document is saved first under the pre-save hash check, and `ExplorerWidget::setActivePath` selects it as soon as the file system model reports it.

## Moving a file to the trash

- A right click on a file row of the Explorer builds "New Markdown File…" and, behind a separator, "Move to Trash"; a folder row and empty space keep the folder-only menu. The entry emits `trashRequested(path)` with the file captured when the menu was built and never opens it.
- `MainWindow::moveFileToTrash` ignores a path outside the opened folder. If the file is the open document and a save or load of it is running, it only shows "The file is being saved or loaded. Try again in a moment." in the status bar.
- Otherwise the confirmation names the file and adds "Its unsaved changes will be lost." when the open document is dirty; the buttons are "Move to Trash" and Cancel, with Cancel as default and Escape. Cancelling changes nothing. After the dialog the window re-checks the captured root, the open document and the in-flight state before it acts.
- The move is `core::moveFileToTrash`, which validates the path (lexical rejection, absolute, regular file or symlink, canonical containment) and uses `QFile::moveToTrash` only: the file can be restored from the trash and is never deleted permanently. A failure shows the system's message for 8 s and leaves the file, the open document and its unsaved text untouched.
- A successful move of the open document stops auto save, drops a deferred external change, calls `DocumentManager::close()` (which makes every late load, save and watch outcome stale) and switches the window to its no-document state. A render result that arrives afterwards belongs to the closed document and is ignored. Finally the status bar shows "Moved \"<name>\" to the trash.".

## Saving, external changes and conflicts

![Save and watch flow](architecture/03-save-and-watch-flow.svg)

- Auto save fires after 2 s of inactivity (`editor/autosaveDelayMs`, 500–60000 ms); Save, Save As, file switch and quit request saves explicitly.
- All file work runs on one serial thread: the file on disk is hashed and compared with `diskHash` before every write, then written with `QSaveFile`; a mismatch aborts with `Conflict`, a missing file with `Removed` (auto save never recreates a deleted file).
- `QFileSystemWatcher` notifications queue a hash task on the same thread; the GUI thread compares the result with the current `diskHash`, so TriMark's own saves are never reported as external changes.
- `MainWindow` resolves an external change: reload if there are no local changes, otherwise one conflict dialog (Reload from disk / Keep my version / Cancel, Cancel as default and Escape).
- A file switch or quit runs only on a clean document; a failed save offers Save As / Discard changes / Cancel. While a load is pending the editor is read-only and Save is disabled.
- The full rule set (save invariants 1–12) is in the shared design; each invariant has a deterministic test in `tst_documentmanager` or `tst_mainwindow`.

## Start-up, single instance and opening files from the file manager

- **Start-up (forward or listen):** after registering the `trimark:` URL scheme and configuring `QApplication`, `main.cpp` resolves positional file arguments with `app::filePathsFromArguments` (skipping options starting with `-` and resolving relative paths against `QDir::currentPath()`). Before creating `Application` or any window, it creates `app::SingleInstance(defaultServerName())` and calls `forwardToRunning(paths)`:
  - If `encodeOpenMessage` refuses the request (a path contains a newline or NUL byte, or the encoded message exceeds 64 KiB), `forwardToRunning` returns `false` without connecting so that start opens the file itself instead of exiting. Otherwise, if a running instance answers on the local socket, the new process writes the `trimark-open/1` message, waits for bytes written and disconnect (bounded by `timeoutMs`, default 1 s), and exits immediately with code `0` without showing a window.
  - Otherwise it calls `listen()` — which takes a `QLockFile` next to the socket (2 s wait, 10 s stale time) to serialise concurrent starts, probes the name with a short (200 ms) connect so a live instance keeps its socket while the new process runs without the channel, and removes only an unanswered (crash-leftover) socket before opening `QLocalServer` with `UserAccessOption` — constructs `Application`, connects `SingleInstance::openRequested` to `Application::openFiles`, calls `application.show()` (so the restored layout applies first), and — if command-line paths were given — calls `application.openFiles(paths)`.
- **File open from Finder or a second start:**
  - On macOS, LaunchServices delivers "Open With" and Dock drops as `QEvent::FileOpen` at launch and while running; `Application::eventFilter` consumes the event and calls `openFiles({event->file()})`.
  - On Linux and Windows (and command-line launches on macOS), a second `TriMark` process forwards the path over the local socket and exits, and the running instance reads the connection asynchronously on the GUI thread (capped at 64 KiB; a stalled client is aborted and released after 2 s) and emits `openRequested(paths)`.
  - `Application::openFiles` calls `MainWindow::openExternalFiles` and `MainWindow::bringToFront`. An empty path list only restores, raises and activates the window. Otherwise the first path passing `MainWindow::canOpenExternally` opens via `requestOpenFile(path, true)` — saving pending edits of the current document first (with the save-failure dialog where Cancel keeps the current document and root) and switching the Explorer root to the file's folder when it lies outside the current root; invalid paths before it show one translated status-bar message naming the first rejected path.

## Background update check

- After `application.show()` (and any initial `openFiles(paths)`), `main.cpp` schedules `application.startUpdateCheck()` via `QTimer::singleShot(0, …)`. Because `Application` does not start a check on its own, tests never hit the network.
- `startUpdateCheck` returns immediately when `updates/checkAtStart` is `false`. Otherwise it shows any stored `updates/latestVersion` newer than `core::applicationVersion()` (ignoring non-`x.y.z` development versions), then checks `core::isUpdateCheckDue(lastUpdateCheck, now)` (due when unset, at least 24 hours ago, or in the future).
- When a check is due, `Application` records `updates/lastCheck = now` first (so an offline machine still tries at most once a day) and starts `app::UpdateChecker`. The single HTTPS `GET` runs asynchronously off the GUI thread via `QNetworkAccessManager` (10 s transfer timeout, `NoLessSafeRedirectPolicy`, no cookies, 256 KiB cap) and never blocks start-up, editing or quit; destroying `Application` aborts any in-flight reply.
- On completion, any failure (offline, timeout, HTTP error including GitHub's 60/hour per-IP unauthenticated rate limit, oversize or malformed JSON) emits `nullopt`, logs at info level (`trimark.update`), and changes nothing visible. A valid release version is stored in `updates/latestVersion`; if newer and the preference is still on, `MainWindow::setAvailableUpdate` shows "Version X.Y.Z available" next to the version in the status bar. Clicking or activating the button with the keyboard opens the fixed constant URL `https://github.com/Zheng-Bote/trimark/releases/latest` via `QDesktopServices::openUrl`.
- Unticking **Preferences → Updates → Check for updates at start** persists `false`, sends no request and hides the status-bar entry immediately; ticking it again restores a stored newer version and starts a network request only if due.

# Verteilungssicht {#section-deployment-view}

## Infrastruktur Ebene 1 {#_infrastructure_level_1}

![Deployment](architecture/05-deployment.svg)

- TriMark runs as one desktop process on the user's machine; the preview runs in Qt WebEngine's Chromium renderer process (`QtWebEngineProcess`).
- The five TriMark libraries and cmark-gfm are linked statically into the executable; Qt is linked dynamically (LGPLv3).
- Qt comes from the Qt installer or the system; cmark-gfm is fetched by CMake at the pinned tag `0.29.0.gfm.13`.
- The application icon ships with the programme: on macOS the bundle names `trimark.icns` in `CFBundleIconFile` and CMake copies it into `Contents/Resources`, on Windows the executable embeds `trimark.ico` through `trimark.rc` (and the Inno Setup installer uses `resources/app-icon/trimark.ico`), on Linux `packaging/linux/build_appimage.sh` installs `packaging/linux/trimark.desktop` and the hicolor icons (16–512 px and SVG), and the window icon comes from the PNG sizes bundled in `trimark_ui`; all files are generated from `resources/app-icon/trimark.svg` by `tools/render-app-icon.sh`.
- **Platform packaging and distribution (unified under `packaging/<platform>/`, ADR 0006):**
  - **Linux (`x86_64` AppImage):** tested and verified by the owner. `packaging/linux/build_appimage.sh` (works from any working directory) builds `TriMark-<version>-x86_64.AppImage` with `linuxdeploy` and `linuxdeploy-plugin-qt` (Qt from `QT_ROOT`), installs `packaging/linux/trimark.desktop` and the hicolor icon sizes, bundles `libqwayland.so` and `wayland-graphics-integration-client/libqt-plugin-wayland-egl.so`, and installs an AppRun hook (`apprun-hooks/trimark-platform.sh`) that starts natively under Wayland when `WAYLAND_DISPLAY` is set and falls back to X11/XWayland with `QTWEBENGINE_CHROMIUM_FLAGS=--disable-gpu-compositing` (avoiding the QtWebEngine GBM buffer abort; user-set values take precedence). Published as a GitHub Release asset.
  - **Windows 11 (`x64`, MSVC, `windows-installer`, ADR 0006):** `packaging/windows/trimark.iss.in` and `packaging/windows/CMakeLists.txt` configure `<build>/packaging/trimark.iss` with the project version, display name ("TriMark Markdown Viewer and Editor"), publisher, URL, staging folder and source paths (`LICENSE`, `resources/app-icon/trimark.ico`, `resources/licenses/THIRD_PARTY_NOTICES.md`), keeping the existing `AppId` so newer installers update earlier installations in place. On Windows, `cmake --build <build> --config Release --target windows-installer` runs `packaging/windows/BuildInstaller.cmake`, which accepts the `Release` configuration only and stops with a message for another configuration, a missing `windeployqt` (`CMAKE_PREFIX_PATH` or `-DTRIMARK_WINDEPLOYQT=<path>`) or a missing Inno Setup 6.3 or later `ISCC.exe` (`x64compatible` requires 6.3; auto-detected or `-DTRIMARK_ISCC=<path>`); otherwise it stages `TriMark.exe` into `<build>/installer-stage`, runs `windeployqt --release` (including Qt WebEngine and translations) and compiles `<build>/dist/TriMark-<version>-windows-x64-setup.exe`. The installer defaults to a per-user install (all-users selectable), offers English and German, creates a Start-menu entry and an optional desktop icon, and installs `LICENSE` and `THIRD_PARTY_NOTICES.md`. (Earlier 0.3.0/0.4.0 releases used `TriMark.Markdown.Viewer.and.Editor_x86_amd64_v<version>_setup.exe`.)
  - **macOS (`Apple Clang`, `macos-dmg`, ADR 0004, released in 0.4.0; moved in ADR 0006):** `packaging/macos/package-macos-dmg.sh` (works from any working directory) builds a Release bundle without tests into `build-release-macos/`, stages a copy in a temporary folder, and runs Qt's `macdeployqt` to bundle the Qt frameworks, plug-ins, WebEngine resources and translations and `QtWebEngineProcess.app`. Before signing, the script inspects every Mach-O file with `otool -L` and stops if any reference points outside the bundle and the system. Releases are signed ad-hoc (`codesign --force --deep --sign -`) and verified with `codesign --verify --deep --strict`; `hdiutil create` writes the compressed read-only image `dist/TriMark-<version>-macos-<arch>.dmg` containing `TriMark.app`, a link to `/Applications`, `LICENSE` and `THIRD_PARTY_NOTICES.md`, verified with `hdiutil verify`, plus a `.sha256` checksum next to it. Options for Developer ID signing (`--sign`) and Apple notarization (`--notarize` via `notarytool`/`stapler`) exist in the script per ADR 0004, but per owner decision are not pursued or tested (see risks).
- **CI:** GitHub Actions runs only the `sdd` gate for every pull request (`.github/workflows/sdd.yml`). There is no automated build or test matrix in CI; regression testing on Linux, macOS and Windows 11 is manual (the owner verified Linux and Windows for 0.4.0; see risks).
- **"Open with TriMark" registrations (`open-with`, ADR 0005; Windows installer in ADR 0006):** TriMark registers only as a candidate ("Open with") and never changes file associations at run time.
  - **macOS:** `resources/macos/Info.plist.in` (assigned via `MACOSX_BUNDLE_INFO_PLIST` in `src/CMakeLists.txt`) keeps all keys of Qt's default template and adds `CFBundleDocumentTypes` for `net.daringfireball.markdown` (role `Editor`, `LSHandlerRank` `Alternate`) and `UTImportedTypeDeclarations` for extensions `md`, `markdown`, `mdown` (`text/markdown`).
  - **Linux:** `packaging/linux/trimark.desktop` declares `Exec=TriMark %F` and `MimeType=text/markdown;text/x-markdown;` (bundled by `packaging/linux/build_appimage.sh`; AppImage users install the desktop entry via an integration tool or `~/.local/share/applications/`).
  - **Windows:** the Inno Setup installer (`packaging/windows/trimark.iss.in`, ADR 0006) writes under `HKA` (`HKCU` for a per-user install, `HKLM` for an all-users install) the ProgID `TriMark.Markdown` (icon and `"{app}\TriMark.exe" "%1"`), `OpenWithProgids` for `.md`, `.markdown` and `.mdown`, and `Applications\TriMark.exe\SupportedTypes`, sets `ChangesAssociations=yes`, never writes the `(Default)` value of an extension key, and removes every entry on uninstall.
  - **`Qt6::Network` deployment:** linked privately only by `trimark_app` among production targets (tests link it too; used by `app::SingleInstance` per ADR 0005 and `app::UpdateChecker` per ADR 0007); `macdeployqt`, `windeployqt` and `linuxdeploy-plugin-qt` deploy it automatically with the other Qt libraries. TLS for the optional update check comes from Qt's platform backend (Schannel on Windows, Secure Transport on macOS, system OpenSSL on Linux).

## Infrastruktur Ebene 2 {#_infrastructure_level_2}

Not needed for 0.4.0.

# Querschnittliche Konzepte {#section-concepts}

## Preview security

![Preview trust boundary](architecture/04-preview-trust-boundary.svg)

- The rendered page is untrusted content behind a trust boundary; everything it may reach is served by TriMark through the `trimark` scheme.
- `trimark://app` serves only bundled assets (shell, `preview.js`, `preview.css`, `qwebchannel.js`, theme and page CSS); `trimark://doc` serves only images inside the document's directory (ADR 0003).
- The CSP is unchanged: it allows scripts and styles only from `trimark://app`, images only from `trimark://doc` and `trimark://app`, and forbids connections, frames, objects and forms. Font-size and custom-colour updates set CSS custom properties (`--trimark-font-size`, `--trimark-c-*`) via CSSOM (`style.setProperty`), so no `unsafe-inline` is needed.
- Each `PreviewWidget` has its own off-the-record profile; the page is destroyed before the profile.
- `PreviewBridge` exposes only read-only properties (`html`, `styles`, `scripts`, `fontSize`, `showFrontmatter`, `scrollTarget`, `colours`) with notify signals; there are no `WRITE` accessors, `Q_INVOKABLE` methods or slots, so the page cannot call into TriMark.
- Custom colours cross the trust boundary only as lower-case `#rrggbb` strings produced by `core::toHex` (plus `scheme` `"light"` or `"dark"`) inside the read-only `colours` map; raw settings or user text never reaches the page because `SettingsManager` parses stored values with `parseHexColour` and ignores anything invalid. As defence in depth, `preview.js` checks every colour entry against `/^#[0-9a-f]{6}$/` and `scheme` against `"light"` / `"dark"` before applying `--trimark-c-*` via CSSOM and adding `html.trimark-custom-colours`; an invalid map is treated as empty and clears the custom properties back to the theme.
- Only link clicks and new-window requests reach `LinkPolicy`: external links go to the system browser, local Markdown files inside the opened folder open in TriMark, in-page fragment links are refused as navigations and routed to `scrollTarget` (`getElementById` only, never a selector), and everything else is blocked.
- Front matter blocks are generated by trusted C++ code with all text HTML-escaped (`QString::toHtmlEscaped()`); outline items are plain text (`QTreeWidgetItem::setText`); heading anchor ids use only letters, digits, `-` and `_` with the `user-content-` prefix so they cannot clash with page ids (`#content`) or globals.

## Single-instance IPC security

- **Per-user local socket only:** `app::SingleInstance` communicates over a local `QLocalServer`/`QLocalSocket` — no listening network port is opened (ADR 0007 separately adds one optional outgoing HTTPS client request in `app::UpdateChecker`). The server name is derived from `organizationDomain`, `applicationName` and the user name (`USER` / `USERNAME`) via SHA-256 (`trimark-<16 hex chars>`), and `QLocalServer::UserAccessOption` restricts connections to the same user. On Linux the socket is placed in the user's runtime directory (`QStandardPaths::RuntimeLocation`, usually `/run/user/<uid>`, mode `0700`), never in the shared `/tmp`; macOS uses the per-user `$TMPDIR`; Windows uses a named pipe. To prevent a concurrent start from replacing a live instance's socket, `listen()` takes a `QLockFile` next to the socket and probes the name with a 200 ms connect: a live instance keeps its socket while the new process runs without the channel, and only an unanswered crash-leftover socket is removed and replaced.
- **Size- and time-bounded protocol:** the sender (`encodeOpenMessage` / `forwardToRunning`) refuses any message the instance would drop (a newline or NUL byte in a path, or a message exceeding 64 KiB), so that start opens the file itself instead of exiting. On the receiver, incoming connections are buffered asynchronously on the GUI thread; each client is capped at 64 KiB (`kMaxOpenMessageBytes`) and a 2 s single-shot timer (`kClientTimeoutMs`) that aborts and releases a stalled client (removing its buffer and scheduling `deleteLater()` independent of `disconnected()`). Oversized, slow, truncated (no trailing `\n`), non-UTF-8, NUL-containing or wrong-magic messages (first line must be `trimark-open/1`) are aborted and dropped.
- **Untrusted paths:** paths arriving from the local socket, command line or `QFileOpenEvent` are treated as untrusted input and validated by `MainWindow::canOpenExternally` (absolute path, not lexically rejected by `core::PathGuard`, existing regular file, Markdown suffix) before any read; no path is ever executed or written.

## Background update check & network privacy

- **Asynchronous off the GUI thread (constitution, architecture rule 4):** `app::UpdateChecker` uses Qt's asynchronous `QNetworkAccessManager`; start-up, editing and quit are never blocked, and an in-flight reply is aborted in the destructor.
- **Opt-out & rate limit:** controlled by `updates/checkAtStart` ("Check for updates at start" in Preferences → Updates, default on). Switched off, TriMark makes no network request and hides the status-bar notice. At most one attempt runs per 24 hours (`updates/lastCheck`), so GitHub's 60/hour per-IP unauthenticated limit is irrelevant in normal use.
- **Privacy & untrusted response:** the request is unauthenticated (no account, no token, no cookies, no telemetry) and transmits only the IP address and `User-Agent: TriMark/<version>`. Redirects cannot downgrade from HTTPS (`NoLessSafeRedirectPolicy`), responses are capped at 256 KiB, `core::latestReleaseVersion` accepts only a JSON object with a strict `v?x.y.z` `tag_name` and neither `draft` nor `prerelease` set, and clicking the status-bar entry opens the fixed `kLatestReleasePageUrl` constant rather than anything from the response. All errors fail silently.

## Further concepts

- **Concurrency:** two private thread pools (rendering; documents with exactly one thread) plus Qt's asynchronous `QNetworkAccessManager` for the optional update check. Workers capture value copies only; results return through `QFutureWatcher` and are checked against generations before they change state. Headings are collected during the off-thread render pass so the GUI thread never parses Markdown.
- **Text handling:** UTF-8 with BOM detection and dominant line ending (LF/CRLF) kept per document; invalid UTF-8 opens read-only and is never written.
- **Layout as data:** `LayoutState` (mode, order, sizes) is pure data; `LayoutManager` applies it to one `QSplitter` (`SidePanelWidget`, `PreviewWidget`, `SourceEditorWidget`); sizes are relative weights.
- **Settings:** `SettingsManager` is the only `QSettings` user, injected everywhere, versioned (`settings/version` = 1) and validated on read (invalid values fall back to defaults; invalid `colours/*` values count as unset and clearing a colour removes its key; invalid `editor/fontSizePt` values fall back to `0` and setting `<= 0` removes the key).

| Key | Type / valid values | Default |
|---|---|---|
| `settings/version` | int | `1` |
| `window/geometry` | `QByteArray` | unset |
| `window/maximized` | bool | `false` |
| `layout/mode` | `explorer` \| `preview` \| `source` \| `preview-source` \| `all` | `all` |
| `layout/order` | string list (permutation of `explorer`, `preview`, `source`) | `explorer`, `preview`, `source` |
| `layout/sizes/{explorer,preview,source}` | int (`1..100000`, relative weights) | `20`, `40`, `40` |
| `session/lastFolder` | path string | empty |
| `appearance/theme` | `system` \| `light` \| `dark` | `system` |
| `editor/autosaveDelayMs` | int (`500..60000`) | `2000` |
| `editor/fontSizePt` | int (`8..32`) | unset (platform fixed-width font size; `0` in `SettingsManager`) |
| `preview/debounceMs` | int (`300..500`) | `300` |
| `preview/fontSizePx` | int (`12..24`) | `15` |
| `preview/frontmatter` | `collapsed` \| `hidden` | `collapsed` |
| `explorer/tab` | `files` \| `contents` | `files` |
| `colours/previewBackground` | opaque `#rrggbb` | unset (theme) |
| `colours/previewText` | opaque `#rrggbb` | unset (theme) |
| `colours/editorBackground` | opaque `#rrggbb` | unset (inherited application palette) |
| `colours/editorText` | opaque `#rrggbb` | unset (inherited application palette) |
| `updates/checkAtStart` | bool | `true` |
| `updates/lastCheck` | ISO 8601 UTC string | unset (check due) |
| `updates/latestVersion` | `x.y.z` string | unset |

- **Theming, custom colours, typography and icons:** appearance is layered from broadest to most specific: (1) the **app-wide colour scheme** (`appearance`) maps `appearance/theme` (`System` | `Light` | `Dark`) onto the whole window via `ApplicationAppearance::applyColourScheme` (`QStyleHints::setColorScheme` / `unsetColorScheme`, falling back to a full-role `fallbackPalette` tracked in the `trimarkFallbackPalette` application property on platforms that ignore `setColorScheme`, and re-applied by `MainWindow` on `QStyleHints::colorSchemeChanged` while forced), which Explorer, Contents, source editor, menus, toolbar and dialogs inherit; (2) the **preview GitHub theme** resolves `appearance/theme` in `ThemeManager` to `Light` or `Dark` for `PreviewWidget` (`github-markdown-css`, `trimark-page-{light,dark}.css` with `:root` `color-scheme`, canvas `#ffffff` / `#0d1117`, `--trimark-fg-muted` / `--trimark-border-muted` and `body { margin: 0 }`, `preview.css` with a centred 860 px column and `var(--trimark-font-size, 15px)`, and `QWebEnginePage::setBackgroundColor` from `core::defaultPreviewColours(theme)`); (3) **per-panel custom colours** (`custom-colours`) override the theme independently for the preview and/or the source editor without re-rendering, with any single unset colour falling back to that panel's active theme default:
  - *Preview:* when at least one preview colour is set, `PreviewWidget` fills any missing colour from `core::defaultPreviewColours(theme_)`, derives a `PreviewPalette` via `core::derivePreviewPalette` (with 8-bit quantised contrast guarantees), sets `QWebEnginePage::setBackgroundColor` to the custom background and publishes the palette through `PreviewBridge.colours`. `preview.js` sets `--trimark-c-background`, `--trimark-c-text`, `--trimark-c-link`, `--trimark-c-code-bg`, `--trimark-c-code-text`, `--trimark-c-border`, `--trimark-c-muted` and `--trimark-c-scheme` on `document.documentElement` and adds `html.trimark-custom-colours`. Scoped id-specificity rules in `preview.css` (`html.trimark-custom-colours #content.markdown-body …`) override `github-markdown-css` (canvas, text, `#content.markdown-body` `color-scheme`, underlined links, code/`pre`, borders on tables/`hr`/`h1`–`h6`/blockquotes, alternating table rows, `h6`, `.footnotes`, `kbd`, `mark`, `::placeholder`) and redefine `--trimark-fg-muted` / `--trimark-border-muted` for front matter. Clearing both colours removes the class and properties, leaving the GitHub themes untouched.
  - *Source editor:* `SourceEditorWidget` fills any unset colour from its inherited default palette (`QApplication::palette(editor_)`), derives an `EditorPalette` and sets `QPalette::Base`, `Text`, `Highlight` and `HighlightedText` (Active and Inactive groups) on the `QPlainTextEdit`; resetting calls `setPalette(QPalette())` so inheritance resumes. `SourceEditorWidget::changeEvent` handles `QEvent::PaletteChange` on the wrapper to re-apply active custom colours after a theme or system light/dark switch so a partial choice adopts the new default. `SourceEditorWidget::setFontSize` adjusts the editor font size (8–32 pt, `0` restores the effective point size of the platform fixed-width font using `QFontInfo` fallback for pixel-based fonts) while keeping the text cursor and vertical scroll position.
  - *Preferences:* `PreferencesDialog` adds a "Source editor" group with a "Font size:" spin box (8–32 pt, suffix `" pt"`, initialised from `sourceEditor_->fontSize()`). In the "Colours" group it displays each colour as a swatch + `#rrggbb` (or "Default"), uses `QColorDialog::getColor` without an alpha channel, receives both preview and editor defaults on open and on live theme changes, and shows a non-blocking hint whenever the effective pair's contrast ratio is below 4.5:1.
  - *Icons:* own SVG icons use `currentColor`; `IconProvider`'s `SvgIconEngine` reads `QApplication::palette()` at paint time (including the disabled state), so toolbar and menu icons re-tint automatically on theme switches.
- **Pre-processor contract:** `IMarkdownPreprocessor` stages are stateless and thread-safe and keep every input line in place (replacing removed blocks with the same number of empty lines) so outline line numbers match the source editor.
- **Internationalisation:** source language English; German translation complete; translators installed for `QLocale::system()` with English fallback.
- **Testing:** one Qt Test executable per area, each test named after its acceptance criterion (`// <feature> AC-<n>`); temporary settings only; `QTRY_*` and gates instead of sleeps; AddressSanitizer runs during review.

# Architekturentscheidungen {#section-design-decisions}

| ADR | Decision |
|---|---|
| [0001](adr/0001-sdd-governance.md) | The project is governed by sdd: constitution, PRD, Tech Spec, Plan, gates; humans decide baselines and ADRs. |
| [0002](adr/0002-tech-stack.md) | Qt 6 Widgets with a Qt WebEngine preview that is updated through a page shell and QWebChannel; cmark-gfm via FetchContent; Conan for other libraries; github-markdown-css. |
| [0003](adr/0003-preview-images-and-svg.md) | The preview's resource root is the document's own directory (images only); Qt Svg is added for own icons. |
| [0004](adr/0004-macos-dmg-packaging.md) | macOS release packaging (ADR 0004, accepted on 2026-12-11): a `macdeployqt`-made, self-contained DMG signed ad-hoc by default; Developer ID signing and notarization are optional; no new dependency, Linux and Windows stay open. |
| [0005](adr/0005-open-with-single-instance.md) | "Open with TriMark" and single instance (ADR 0005, accepted on 2026-12-12): command-line paths and `QFileOpenEvent`, single running instance per user over `QLocalServer`/`QLocalSocket` (local socket only, opening no network connection — ADR 0007 later adds one optional outgoing HTTPS request via `app::UpdateChecker` in the same `trimark_app` target; tests link `Qt6::Network` too), `trimark-open/1` protocol (64 KiB / 2 s limits, untrusted paths), candidate-only registrations (`Info.plist` rank `Alternate`, `packaging/linux/trimark.desktop` `MimeType`/`%F`, Windows installer entries in [ADR 0006](adr/0006-packaging-layout-and-windows-installer.md)). |
| [0006](adr/0006-packaging-layout-and-windows-installer.md) | Packaging layout and Windows installer (ADR 0006, accepted on 2026-12-12): release tooling lives under `packaging/<platform>/` (`packaging/linux/`, `packaging/macos/`, `packaging/windows/`, leaving `tools/` for developer tools only); CMake configures `<build>/packaging/trimark.iss` from `packaging/windows/trimark.iss.in` and on Windows the `windows-installer` target runs `packaging/windows/BuildInstaller.cmake` (Release only) to stage `TriMark.exe`, run `windeployqt --release` and build `TriMark-<version>-windows-x64-setup.exe` with Inno Setup 6.3 or later (`ISCC.exe`, release tool only); registers "Open with" for `.md`/`.markdown`/`.mdown` under `HKA` (`TriMark.Markdown`, `OpenWithProgids`, `Applications\TriMark.exe\SupportedTypes`), never as default, removed on uninstall. |
| [0007](adr/0007-update-check.md) | Checking GitHub for a newer release (ADR 0007, accepted on 2026-12-12): one optional unauthenticated outgoing HTTPS GET to the GitHub REST API (`api.github.com/repos/Zheng-Bote/trimark/releases/latest`) at most once per 24 h via `QNetworkAccessManager` in `app::UpdateChecker` (`Qt6::Network` stays private to `trimark_app`), strict QtCore-only parsing and schedule in `core::UpdateInfo` (256 KiB cap, `v?x.y.z`, drafts/pre-releases ignored), silent failure, permanent status-bar button opening the fixed latest-release URL, opt-out preference "Check for updates at start" (default on). |

Feature-level decisions (save invariants, platform menu roles, layout rules) are recorded in the shared design [`notes/mvp-reader-architecture.md`](notes/mvp-reader-architecture.md) and bind the Tech Specs.

# Qualitätsanforderungen {#section-quality-scenarios}

## Übersicht der Qualitätsanforderungen {#_quality_requirements_overview}

The quality goals of section 1 are made checkable by the acceptance criteria of the archived and active PRDs; every criterion has at least one named Qt Test.

## Qualitätsszenarien {#_quality_scenarios}

| Goal | Scenario | Expected reaction |
|---|---|---|
| No data loss | The user types while a save is running and then opens another file. | The new text is saved before the switch (`editsDuringSaveReachDiskBeforeSwitch`). |
| No data loss | Another program changes the open file while the user has unsaved changes. | Auto save pauses; one conflict dialog; nothing is overwritten without the user's choice. |
| No data loss | The open file is deleted and the user quits. | The file is not recreated silently; the user chooses Save As, Discard or Cancel. |
| No data loss | The user creates a file with the name of an existing file or chooses "Move to Trash" on an open dirty file. | Creation fails without truncating the existing file (`QIODevice::NewOnly`); trashing warns about unsaved changes (Cancel default) and only moves to the system trash (`QFile::moveToTrash`), never deletes permanently. |
| Safe preview | A document references `../secret.png`, a remote image and a `javascript:` link. | None of them is loaded or executed; the image above the document's directory is denied. |
| Safe preview | YAML front matter or a heading contains `<script>` or `<img onerror=…>`. | Shown as escaped plain text in the preview and plain text in the outline; CSP and read-only bridge are unchanged. |
| Safe preview | A stored `colours/*` value contains CSS injection text such as `red;} body{display:none`. | Rejected by `SettingsManager` (`parseHexColour`) as unset; `preview.js` also re-validates `/^#[0-9a-f]{6}$/` and falls back to theme colours; CSP is unchanged. |
| Responsiveness | A 5 MB document is saved. | The save runs off the GUI thread; the event loop keeps running (`savesFiveMegabytesOffTheGuiThread`). |
| Responsiveness | The user types in a document with many headings. | Headings are extracted on the render thread in the same cmark-gfm pass; `OutlineWidget` skips rebuilds when the outline is unchanged. |
| GitHub fidelity | A document with tables, task lists, strikethrough and YAML front matter is opened in dark theme. | The preview matches GitHub's rendering and dark canvas colour without a white frame; front matter is collapsed instead of rendering as `<hr>`/`<h2>`. |

# Risiken und technische Schulden {#section-technical-risks}

1. **No automated cross-platform CI build/test matrix:** GitHub Actions runs only the `sdd` gate; there is no automated build or test matrix, so regression testing on macOS (Apple Clang), Linux (`x86_64` AppImage under Wayland and X11/XWayland) and Windows 11 (MSVC) is manual (the owner verified Linux and Windows for 0.4.0). In addition, two tests (`tst_mainwindow.cpp`, `tst_previewwidget.cpp`) still use the Qt 6.12-only `QDragEnterEvent(QPointF, …)` constructor although Qt 6.10 is the declared minimum.
2. **Platforms that ignore `QStyleHints::setColorScheme`:** Qt documents `setColorScheme` as advisory; some Linux platform themes and the `offscreen` test platform ignore it. On those platforms `ApplicationAppearance` falls back to an explicit application `QPalette` (tracked via `trimarkFallbackPalette`), which covers widget palettes but cannot theme non-palette platform chrome (such as native window title bars).
3. **Platform behaviour:** file watching differs per platform (inotify loses the watch on unlink + create; Windows may report locked files). The pre-save hash check protects the data, but external changes may be noticed late. Network drives may not report changes at all.
4. **Qt WebEngine footprint and Linux GPU compositing:** large binaries (~120–150 MB packaged) and slower start; MSVC is required on Windows (ADR 0002). Under Linux X11/XWayland, QtWebEngine can abort on GBM buffer creation; the AppImage works around this with an AppRun hook setting `--disable-gpu-compositing` when not running natively on Wayland.
5. **No Developer ID signing or Apple notarization (accepted decision):** TriMark ships packages for all three platforms under `packaging/<platform>/`: a Linux AppImage (`packaging/linux/build_appimage.sh`), a Windows 11 Inno Setup 6.3+ installer (`packaging/windows/trimark.iss.in`, target `windows-installer`, ADR 0006), and a self-contained, ad-hoc signed macOS DMG (`packaging/macos/package-macos-dmg.sh`, ADR 0004). The owner decided **not** to perform Developer ID signing or Apple notarization for the macOS DMG — the `--sign` and `--notarize` options exist in `packaging/macos/package-macos-dmg.sh` per ADR 0004, but are untested and not pursued. Gatekeeper on another Mac therefore requires right click → Open (or removing `com.apple.quarantine`); Windows and Linux packages are likewise unsigned. The DMG is built for the build machine's architecture only (no universal binary).
6. **SDD-025 warnings:** sdd does not recognise Qt Test slots as test declarations; the warnings are accepted and reported upstream (sdd_studio issue #41).
7. **`MainWindow` size:** orchestration of saves, dialogs, file creation/trash, drops and panel wiring is concentrated in `MainWindow` (~1,900 lines); a dedicated document-session controller is a candidate refactoring before larger features.
8. **Extension interfaces:** `IPreviewAssetProvider`, `IMarkdownPreprocessor` and `IHtmlPostprocessor` are used by two built-in extensions (`GithubThemeAssets`, `FrontmatterExtension`), while `Command` and external extensions remain untested beyond tests. The line-preserving pre-processor contract is documented in `IMarkdownPreprocessor.hpp` but convention-based rather than enforced at runtime.
9. **Open-with start-up race and manual Windows installer verification (`open-with`, ADR 0005; `windows-installer`, ADR 0006):** Windows "Open with" registration is implemented in `packaging/windows/trimark.iss.in` (ADR 0006), but compiling the installer with `ISCC.exe` and verifying Explorer registration/uninstall can only be tested manually on Windows (CI checks only the template and generated `.iss` script). In addition, if two first starts launch at the exact same moment, `listen()` serialises them with a `QLockFile` and probes the socket before taking over: the live instance keeps its socket and the second `listen()` returns `false`, so both may run with the second running without the channel (accepted in ADR 0005 as rare and harmless).
10. **Optional outgoing update check (`update-check`, ADR 0007):** TriMark now contacts GitHub by default once a day unless switched off in Preferences. On Linux the AppImage relies on a loadable system OpenSSL library for Qt Network TLS (failing silently if unavailable), and the GitHub API/release URLs are compiled in (moving the repository requires a release with updated URLs).

# Glossar {#section-glossary}

| Term | Definition |
|---|---|
| GFM | GitHub-Flavored Markdown, rendered by cmark-gfm. |
| `diskHash` | SHA-256 of the bytes TriMark last read from or wrote to the open file; the basis of conflict detection. |
| Document generation | Counter that identifies one loaded document; save results for another generation change nothing. |
| `SaveMode` | `Auto` (never recreates a removed file), `Explicit` (File → Save), `KeepMine` (overwrites an external change the user has seen). |
| `trimark://app`, `trimark://doc` | URL scheme of the preview: bundled assets and guarded document images. |
| Layout mode | One of ExplorerOnly, PreviewOnly, SourceOnly, PreviewSource, All. |
| Save invariants | The twelve binding rules for saving in the shared design. |
| `Outline`, `OutlineEntry` | List of H1–H6 headings (`level`, plain `text`, `anchor`, 1-based `line`) collected during the cmark-gfm AST pass. |
| `user-content-<slug>` | Stable, unique GitHub-style anchor id inserted into every heading in the preview for outline jumps and in-page links. |
| Front matter | Leading YAML block delimited by `---` and `---`/`...`, stripped line-preservingly before cmark-gfm and shown as an escaped `<details>` block (or hidden). |
| `CustomColours` | Optional user-chosen background and text colours for one panel (`ColourTarget::Preview` or `ColourTarget::Editor`); an unset colour falls back to the panel's current default (GitHub theme or inherited application palette). |
| `PreviewPalette`, `EditorPalette` | Contrast-checked palettes derived in `core/ColourScheme` from background and text colours (quantised to 8-bit RGB before measurement; derived text ≥ 4.5:1, preview borders ≥ 1.5:1). |
| `html.trimark-custom-colours` | Root CSS class toggled by `preview.js` when a validated custom colour map is active, enabling the `--trimark-c-*` override block in `preview.css`. |
| `NewFileError` | Reason a new Markdown file was refused or failed: `EmptyName`, `InvalidName`, `OutsideRoot`, `AlreadyExists` (never overwritten) or `IoError` (system message). |
| `FileTrash` | `core::moveFileToTrash`: validated move of one file of the opened folder to the system trash, never a permanent delete; the same function rejects folders and paths outside the root. |
| No-document state | The window without a file: empty editor, preview and "Contents", read-only editor, Save/Save As/Reload disabled, title `TriMark`. Used before the first file is opened and after the open document was moved to the trash. |
| `trimarkFallbackPalette` | Dynamic property on `QCoreApplication::instance()` storing the `QPalette` reported after `ApplicationAppearance` installs a fallback palette, so TriMark removes only a palette it installed itself. |
| DMG | Apple disk image of a release, built by `packaging/macos/package-macos-dmg.sh` (ADR 0004, moved in ADR 0006): the self-contained `TriMark.app`, a link to `/Applications`, `LICENSE` and the third-party notices, plus a `.sha256` next to it. |
| `trimark-open/1` | Line-oriented UTF-8 protocol over the per-user `QLocalSocket` single-instance channel (ADR 0005): magic line followed by newline-terminated paths, max 64 KiB (refused by the sender if exceeded or if a path contains `\n` or `\0`), 2 s stalled-client release timeout; an empty path list only activates the running window. |

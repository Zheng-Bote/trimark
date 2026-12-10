---
status: active
release: "0.1.0"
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

TriMark is a cross-platform desktop Markdown reader and editor for documentation folders. It opens a folder, lists its Markdown files in an explorer, renders the selected file as GitHub-Flavored Markdown (GFM) in a live preview and lets the user edit the source. Version 0.1.0 is the MVP, delivered as four features:

| Feature | Scope | PRD |
|---|---|---|
| `mvp-reader-1-core` | open folder and file, decode UTF-8, render GFM, explorer, source editor | [PRD](archive/prd/mvp-reader-1-core.md) |
| `mvp-reader-2-preview` | secure web preview, local images, links, light/dark GitHub theme | [PRD](archive/prd/mvp-reader-2-preview.md) |
| `mvp-reader-3-layout` | panel layouts, menus, toolbar, preferences, session restore | [PRD](archive/prd/mvp-reader-3-layout.md) |
| `mvp-reader-4-persistence` | auto save, Save/Save As, file watching and conflicts, drag & drop, German UI | [PRD](archive/prd/mvp-reader-4-persistence.md) |

The durable rules are in the [constitution](../constitution.md); the shared design of the four features is [`notes/mvp-reader-architecture.md`](notes/mvp-reader-architecture.md).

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

- **Language and toolkit:** C++23, Qt 6 (≥ 6.10, developed on 6.12.1) with Widgets, WebEngine, WebChannel, Concurrent, Svg, LinguistTools, Test; CMake ≥ 3.28 (ADR 0002, ADR 0003).
- **Platforms:** Linux (GCC), macOS (Apple Clang), Windows (MSVC; MinGW is excluded because Qt WebEngine needs MSVC), warning-free with the project's flags.
- **Licences:** permissive dependencies only; Qt under LGPLv3, linked dynamically; TriMark itself under Apache-2.0.
- **Dependencies:** Conan first, FetchContent at a pinned tag only when ConanCenter lacks a recipe (cmark-gfm); every new dependency needs an ADR.
- **Process:** Spec-Driven Development with `sdd`: PRD → Tech Spec → Plan → tests per criterion; issue → branch → pull request; the human merges and decides ADRs.
- **Code rules:** no global mutable state or singletons, `tr()` for every visible string, SPDX header and Doxygen comment in every file.

# Kontextabgrenzung {#section-context-and-scope}

## Fachlicher Kontext {#_business_context}

![System context (D2)](architecture/00-system-context.svg)

- The only person is the desktop user; TriMark has no server, account or network service.
- Documents and their images live in the local file system. TriMark reads them, writes them atomically and watches the open file for changes by other programs.
- Settings (layout, theme, session, preferences) go to the platform's settings store through `QSettings`. Nothing else is persisted.
- External links leave TriMark: they are handed to the system browser and never opened inside the preview.
- Remote web resources are deliberately outside the system: the preview never loads them (CSP and link policy, ADR 0002).

The same context as a C4 system context view (Structurizr); it adds the technology of each relationship:

![System context (C4)](architecture/structurizr/SystemContext.svg)

![C4 legend](architecture/structurizr/SystemContext-key.svg)

## Technischer Kontext {#_technical_context}

| Partner | Channel | Implemented by |
|---|---|---|
| User | Qt Widgets GUI, keyboard shortcuts, drag & drop of one Markdown file | `MainWindow`, panels in `src/widgets` |
| Local file system | `QFile` reads, `QSaveFile` atomic writes, `QFileSystemWatcher`, SHA-256 hashes | `DocumentManager`, `TextCodec` |
| Settings store | `QSettings` (plist, registry, INI) | `SettingsManager` (the only QSettings user) |
| System browser | `QDesktopServices::openUrl` for `http`, `https`, `mailto` | `PreviewPage`, `LinkPolicy` |
| Operating system | colour scheme (`QStyleHints::colorScheme`), locale (`QLocale::system`), file-change events | `ThemeManager`, `Application`, `DocumentManager` |

# Lösungsstrategie {#section-solution-strategy}

| Goal | Approach |
|---|---|
| No data loss | One serial document thread; every save re-hashes the file and compares it with the hash last read or written; `QSaveFile`; explicit save modes (`Auto`, `Explicit`, `KeepMine`); twelve save invariants with one test each ([shared design, "Save invariants"](notes/mvp-reader-architecture.md)). |
| Safe preview | Page shell loaded once from `trimark://app`; content replaced through a read-only `QWebChannel` bridge; strict CSP; off-the-record profile per preview; only the document's directory is readable, only images (ADR 0002, ADR 0003). |
| Responsiveness | Rendering on a `QtConcurrent` pool with debounce and newest-result delivery; document I/O on its own one-thread pool; results applied on the GUI thread via `QFutureWatcher`. |
| GitHub fidelity | cmark-gfm 0.29.0.gfm.13 with the GitHub extensions; vendored github-markdown-css 5.9.0 in light and dark. |
| Extensibility | `ExtensionRegistry` with Markdown pre-processors, HTML post-processors, preview asset providers and commands; the GitHub theme is the first extension. |
| Testability | `core` has no Widgets or WebEngine dependency; dialogs go through injectable handlers; tests use temporary settings and deterministic gates instead of sleeps. |

# Bausteinsicht {#section-building-block-view}

## Whitebox Gesamtsystem {#_whitebox_overall_system}

![Building blocks](architecture/01-building-blocks.svg)

- Six CMake targets: five static libraries (`trimark_core`, `trimark_extensions`, `trimark_widgets`, `trimark_ui`, `trimark_app`) and the `TriMark` executable, which links `trimark_app`.
- Dependencies run one way: `app` → `ui` → `widgets` → `core`, `ui` → `core`, `extensions` → `core` (constitution, architecture 1). `core` includes neither Qt Widgets nor Qt WebEngine and is unit-testable without a GUI.
- `core` owns documents (`DocumentManager`, `TextCodec`, `AutoSaveController`), rendering (`RenderScheduler`, `RenderPipeline`, `MarkdownRenderer`), the security policies, settings and layout state, and the extension interfaces.
- `widgets` owns the three panels; the preview's web-specific classes (`PreviewPage`, `PreviewBridge`, `PreviewSchemeHandler`) live here because they need Qt WebEngine.
- `ui` owns the main window, the layout manager, dialogs and icons; `app` wires everything together and installs the translators.
- Each target owns its Qt resources: CSS in `extensions`, the preview shell in `widgets`, icons and third-party notices in `ui`.

## Ebene 2 {#_level_2}

| Block | Responsibility | Key interfaces |
|---|---|---|
| `DocumentManager` | load, save, Save As, watch; owns `diskHash`, revision and document generation | `open`, `save(SaveMode)`, `saveAs`; signals `documentLoaded`, `loadFailed`, `saved`, `saveConflict`, `saveFailed`, `externalChange`, `fileRemoved` |
| `RenderScheduler` | debounced, off-thread rendering; drops outdated results | `requestRender`, signal `rendered(RenderResult)` |
| `RenderPipeline` | pre-processors → `MarkdownRenderer` (cmark-gfm, `LocalUrlRewriter`) → post-processors | `render(RenderInput)` |
| Policies | `PathGuard` (lexical path checks), `ResourcePolicy` (images in the document's directory), `LinkPolicy` (External / LocalMarkdown / InPage / Blocked), `PreviewUrl` (`trimark://doc` format) | pure functions, unit-tested |
| `SettingsManager`, `LayoutState` | typed settings with validation and versioning; the panel layout as data | injected `QSettings`, `layout()`, `setLayout()` |
| `ExtensionRegistry` | collects extensions and builds the immutable pipeline | `register…`, `createPipeline()` |
| `PreviewWidget` | web view, own profile, scheme handler, bridge, drop forwarding | `setHtml`-free updates through `PreviewBridge` |
| `MainWindow` | actions and menus, file switch and quit orchestration, conflict and save-failure dialogs, drops | injectable dialog handlers for tests |

## Ebene 3 {#_level_3}

Not needed for 0.1.0; the classes of level 2 are documented in their headers (Doxygen).

# Laufzeitsicht {#section-runtime-view}

## Editing and live preview

![Render flow](architecture/02-render-flow.svg)

- Each edit restarts the debounce timer (default 300 ms, setting `preview/debounceMs`); only then is a render task started with an immutable snapshot of text, document path and root.
- The pipeline runs on the render pool: pre-processors, cmark-gfm (raw HTML omitted because `CMARK_OPT_UNSAFE` is not set), `LocalUrlRewriter` (local images and links become `trimark://doc/...` URLs), post-processors.
- Results that are older than the latest request are dropped; the newest result updates `PreviewBridge.html` on the GUI thread.
- `preview.js` replaces the page body through `QWebChannel`; the page is never reloaded, so scroll position and scripts survive (ADR 0002).
- Images are fetched by the page from `trimark://doc/img/...`; `PreviewSchemeHandler` checks each request with `ResourcePolicy` and denies everything else.

## Saving, external changes and conflicts

![Save and watch flow](architecture/03-save-and-watch-flow.svg)

- Auto save fires after 2 s of inactivity (`editor/autosaveDelayMs`, 500–60000 ms); Save, Save As, file switch and quit request saves explicitly.
- All file work runs on one serial thread: the file on disk is hashed and compared with `diskHash` before every write, then written with `QSaveFile`; a mismatch aborts with `Conflict`, a missing file with `Removed` (auto save never recreates a deleted file).
- `QFileSystemWatcher` notifications queue a hash task on the same thread; the GUI thread compares the result with the current `diskHash`, so TriMark's own saves are never reported as external changes.
- `MainWindow` resolves an external change: reload if there are no local changes, otherwise one conflict dialog (Reload from disk / Keep my version / Cancel, Cancel as default and Escape).
- A file switch or quit runs only on a clean document; a failed save offers Save As / Discard changes / Cancel. While a load is pending the editor is read-only and Save is disabled.
- The full rule set (save invariants 1–12) is in the shared design; each invariant has a deterministic test in `tst_documentmanager` or `tst_mainwindow`.

# Verteilungssicht {#section-deployment-view}

## Infrastruktur Ebene 1 {#_infrastructure_level_1}

![Deployment](architecture/05-deployment.svg)

- TriMark runs as one desktop process on the user's machine; the preview runs in Qt WebEngine's Chromium renderer process (`QtWebEngineProcess`).
- The five TriMark libraries and cmark-gfm are linked statically into the executable; Qt is linked dynamically (LGPLv3).
- Qt comes from the Qt installer or the system; cmark-gfm is fetched by CMake at the pinned tag `0.29.0.gfm.13`.
- GitHub Actions runs the sdd gate for every pull request. Builds and tests run locally on macOS; a CI build and test matrix for Linux, macOS and Windows is prepared but not yet active (see risks).
- Packaging and installers are not part of 0.1.0 (see risks).

## Infrastruktur Ebene 2 {#_infrastructure_level_2}

Not needed for 0.1.0.

# Querschnittliche Konzepte {#section-concepts}

## Preview security

![Preview trust boundary](architecture/04-preview-trust-boundary.svg)

- The rendered page is untrusted content behind a trust boundary; everything it may reach is served by TriMark through the `trimark` scheme.
- `trimark://app` serves only bundled assets (shell, `preview.js`, `qwebchannel.js`, theme CSS); `trimark://doc` serves only images inside the document's directory (ADR 0003).
- The CSP allows scripts and styles only from `trimark://app`, images only from `trimark://doc` and `trimark://app`, and forbids connections, frames, objects and forms.
- Each `PreviewWidget` has its own off-the-record profile; the page is destroyed before the profile.
- `PreviewBridge` exposes only read-only properties (`html`, `styles`, `scripts`); the page cannot call into TriMark.
- Only link clicks and new-window requests reach `LinkPolicy`: external links go to the system browser, local Markdown files inside the opened folder open in TriMark, everything else is blocked.

## Further concepts

- **Concurrency:** two private thread pools (rendering; documents with exactly one thread). Workers capture value copies only; results return through `QFutureWatcher` and are checked against generations before they change state.
- **Text handling:** UTF-8 with BOM detection and dominant line ending (LF/CRLF) kept per document; invalid UTF-8 opens read-only and is never written.
- **Layout as data:** `LayoutState` (mode, order, sizes) is pure data; `LayoutManager` applies it to one `QSplitter`; sizes are relative weights.
- **Settings:** `SettingsManager` is the only `QSettings` user, injected everywhere, versioned (`settings/version`) and validated on read.
- **Theming and icons:** the theme follows the system colour scheme; own SVG icons use `currentColor` and are tinted from the palette, including the disabled state.
- **Internationalisation:** source language English; German translation complete; translators installed for `QLocale::system()` with English fallback.
- **Testing:** one Qt Test executable per area, each test named after its acceptance criterion (`// <feature> AC-<n>`); temporary settings only; `QTRY_*` and gates instead of sleeps; AddressSanitizer runs during review.

# Architekturentscheidungen {#section-design-decisions}

| ADR | Decision |
|---|---|
| [0001](adr/0001-sdd-governance.md) | The project is governed by sdd: constitution, PRD, Tech Spec, Plan, gates; humans decide baselines and ADRs. |
| [0002](adr/0002-tech-stack.md) | Qt 6 Widgets with a Qt WebEngine preview that is updated through a page shell and QWebChannel; cmark-gfm via FetchContent; Conan for other libraries; github-markdown-css. |
| [0003](adr/0003-preview-images-and-svg.md) | The preview's resource root is the document's own directory (images only); Qt Svg is added for own icons. |

Feature-level decisions (save invariants, platform menu roles, layout rules) are recorded in the shared design [`notes/mvp-reader-architecture.md`](notes/mvp-reader-architecture.md) and bind the Tech Specs.

# Qualitätsanforderungen {#section-quality-scenarios}

## Übersicht der Qualitätsanforderungen {#_quality_requirements_overview}

The quality goals of section 1 are made checkable by the acceptance criteria of the four PRDs; every criterion has at least one named Qt Test.

## Qualitätsszenarien {#_quality_scenarios}

| Goal | Scenario | Expected reaction |
|---|---|---|
| No data loss | The user types while a save is running and then opens another file. | The new text is saved before the switch (`editsDuringSaveReachDiskBeforeSwitch`). |
| No data loss | Another program changes the open file while the user has unsaved changes. | Auto save pauses; one conflict dialog; nothing is overwritten without the user's choice. |
| No data loss | The open file is deleted and the user quits. | The file is not recreated silently; the user chooses Save As, Discard or Cancel. |
| Safe preview | A document references `../secret.png`, a remote image and a `javascript:` link. | None of them is loaded or executed; the image above the document's directory is denied. |
| Responsiveness | A 5 MB document is saved. | The save runs off the GUI thread; the event loop keeps running (`savesFiveMegabytesOffTheGuiThread`). |
| GitHub fidelity | A document with tables, task lists and strikethrough is opened. | The preview matches GitHub's rendering and theme. |

# Risiken und technische Schulden {#section-technical-risks}

1. **Linux and Windows are untested in 0.1.0:** TriMark is designed for all three platforms, but only macOS has been built and tested. The prepared CI matrix (pull request #16) already showed that two tests use a Qt 6.12-only API, although Qt 6.10 is the minimum; it is to be completed after the release.
2. **Platform behaviour:** file watching differs per platform (inotify loses the watch on unlink + create; Windows may report locked files). The pre-save hash check protects the data, but external changes may be noticed late. Network drives may not report changes at all.
3. **Qt WebEngine footprint:** large binaries (~150–200 MB) and slower start; MSVC is required on Windows (ADR 0002).
4. **No packaging yet:** 0.1.0 has no installers, code signing or Qt deployment step; users build from source.
5. **SDD-025 warnings:** sdd does not recognise Qt Test slots as test declarations; the warnings are accepted and reported upstream (sdd_studio issue #41).
6. **`MainWindow` size:** orchestration of saves, dialogs and drops is concentrated in `MainWindow` (~1,400 lines); a dedicated document-session controller is a candidate refactoring before larger features.
7. **Extension interfaces are untested by real extensions** beyond the GitHub theme; their shape may change with the first syntax-highlighting or Mermaid extension.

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

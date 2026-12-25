# Changelog

All notable changes to this project will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.1.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [Unreleased]

### Added

- Software bill of materials (`macos-sbom`): `packaging/macos/package-macos-dmg.sh`
  writes `TriMark-<version>-macos-<arch>.spdx.json` (SPDX 2.3) next to the disk
  image. It lists the bundled Qt libraries, their third-party code, the Chromium
  components and the entries of `THIRD_PARTY_NOTICES.md`, and fails when a
  bundled binary is unknown. `--no-sbom` skips it.

## [0.6.0] - 2026-12-25

### Added

- View options (`view-options`): the "Explorer" switch (`Ctrl+9`, View menu and
  toolbar) adds or removes the Explorer next to Preview only and Source only.
  Each of the two views keeps its own choice when the view changes; in
  Preview+Source switching it on changes to Three Panel and in Three Panel
  switching it off changes back to Preview+Source, while in Explorer only the
  switch is on and disabled. The choices persist under
  `layout/explorerWithPreview` and `layout/explorerWithSource` (missing or
  invalid values mean off) and Reset Layout clears both. The "Full-Width
  Preview" switch (`Ctrl+0`, View menu and toolbar) lets the preview text use
  the full width of its panel instead of the 860 px column, applies without
  re-rendering, keeps the relative scroll position, is disabled in views
  without a preview and persists under `preview/fullWidth` (default off). Both
  switches have theme-following icons and German translations.

### Changed

- "Two Panel" is now named "Preview+Source" (German "Vorschau+Quelltext").

### Fixed

- Preview: a heading activated right after the content changed stays at the top;
  previously the preview could jump back to the old scroll position.
- A program that empties a file before it writes it no longer causes two
  conflict dialogs: TriMark reads a changed file 100 ms after the first event.
- Saving tries up to three more times, 100 ms apart, when the file cannot be
  replaced because another program, such as a virus scanner on Windows, has it
  open for a moment. Every attempt checks first whether the file was changed.

## [0.5.1] - 2026-12-25

Tagged source version without pre-built binaries; the latest binaries are those
of 0.5.0.

### Added

- CI build and test matrix (ADR 0008): every pull request is built and tested on
  Linux (GCC), macOS (Apple Clang) and Windows (MSVC 2022) with warnings as
  errors.

### Changed

- Minimum Qt version raised to 6.12 (ADR 0008).

### Fixed

- Windows: TriMark now recognises the open document even when a path differs
  only in letter case; previously moving it to the trash skipped the warning
  about unsaved changes.
- "Save As" to the open document in another spelling now checks for external
  changes instead of overwriting them silently on Windows. An open symlink is
  recognised in another spelling when it is moved to the trash (#67).

## [0.5.0] - 2026-12-12

### Added

- Update check (`update-check`, ADR 0007): after start TriMark asynchronously
  queries the GitHub REST API
  (`https://api.github.com/repos/Zheng-Bote/trimark/releases/latest`,
  `Accept: application/vnd.github+json`, `User-Agent: TriMark/<version>`, no
  token, no cookies, 10 s transfer timeout, HTTPS-only redirects via
  `NoLessSafeRedirectPolicy`, 256 KiB response limit) at most once per 24 hours
  in the background to check whether a newer release exists. `core::UpdateInfo`
  (QtCore only) strictly parses the untrusted JSON response (`tag_name` as
  `x.y.z` with optional `v`, ignoring drafts and pre-releases), compares
  versions with `QVersionNumber`, and decides when a check is due;
  `app::UpdateChecker` owns `QNetworkAccessManager` (`Qt6::Network` remains
  private to `trimark_app` among production targets), aborts an in-flight
  request on destruction, and handles every failure (offline, timeout, HTTP
  error including the 60/hour per-IP unauthenticated rate limit, oversize or
  invalid answer) silently with info-level logging only.
  `Application::startUpdateCheck` is scheduled from `main()` via
  `QTimer::singleShot(0, …)` so tests never touch the network, persists
  `updates/checkAtStart` (default `true`), `updates/lastCheck` (ISO 8601 UTC)
  and `updates/latestVersion` via `SettingsManager`, and shows a
  keyboard-accessible permanent status-bar button ("Version X.Y.Z available")
  next to the running version in `MainWindow` that opens the fixed URL
  `https://github.com/Zheng-Bote/trimark/releases/latest` in the default browser
  (`QDesktopServices::openUrl`). Preferences → Updates adds the "Check for
  updates at start" checkbox (default on; switching it off sends no request and
  hides the status-bar entry), with German translations in `i18n/trimark_de.ts`.
  New tests: `tst_updateinfo`, `tst_updatechecker`,
  `tests/tools/test_update_check_docs.sh`, plus new cases in
  `tst_settingsmanager`, `tst_preferencesdialog` and `tst_translations`.
- Windows installer (`windows-installer`, ADR 0006): `packaging/windows/trimark.iss.in`
  and `packaging/windows/CMakeLists.txt` generate `<build>/packaging/trimark.iss`
  from CMake with the project version, application name ("TriMark Markdown
  Viewer and Editor"), publisher, URL, staging directory and source-tree paths
  for `LICENSE`, `resources/app-icon/trimark.ico` and
  `resources/licenses/THIRD_PARTY_NOTICES.md`, keeping the existing `AppId` so
  newer installers update earlier installations in place. On Windows,
  `cmake --build <build> --config Release --target windows-installer` runs
  `packaging/windows/BuildInstaller.cmake`, which builds from the `Release`
  configuration only and stops with a message for any other configuration, a
  missing `windeployqt` (`CMAKE_PREFIX_PATH` or `-DTRIMARK_WINDEPLOYQT=<path>`),
  or a missing Inno Setup 6.3 or later `ISCC.exe` (needed for `x64compatible`;
  auto-detected or passed via `-DTRIMARK_ISCC=<path>`, naming the generated
  `.iss`); otherwise it installs `TriMark.exe` into `<build>/installer-stage/bin`,
  runs `windeployqt --release` and compiles
  `<build>/dist/TriMark-<version>-windows-x64-setup.exe`. The installer defaults to a
  per-user install (all-users selectable), offers English and German, creates a
  Start-menu entry and an optional desktop icon, installs `LICENSE` and
  `THIRD_PARTY_NOTICES.md`, and registers "Open with" for `.md`, `.markdown` and
  `.mdown` (ProgID `TriMark.Markdown`, `OpenWithProgids`,
  `Applications\TriMark.exe\SupportedTypes`, `ChangesAssociations=yes`) under
  `HKA` (`HKCU` per user or `HKLM` for all users), never setting TriMark as the
  default application and removing every entry on uninstall. New tests:
  `tests/tools/test_windows_installer_script.sh` and
  `tests/tools/test_packaging_layout.sh`.
- Open with TriMark (`open-with`, ADR 0005): Markdown files can now be opened
  with TriMark from the file manager and the command line (`TriMark <file>…`,
  ignoring options starting with `-` and resolving relative paths against the
  working directory) as well as via `QFileOpenEvent` on macOS (Finder "Open
  With" and Dock drops, both at launch and while running). A single running
  instance per user is maintained over a local socket
  (`QLocalServer`/`QLocalSocket`, adding `Qt6::Network` privately to
  `trimark_app` as the only production target; tests link it too): the server
  name uses a per-user SHA-256 hash and `QLocalServer::UserAccessOption`,
  placing the socket in the user's runtime directory on Linux
  (`QStandardPaths::RuntimeLocation`, usually `/run/user/<uid>`, mode `0700`,
  never `/tmp`), in the per-user `$TMPDIR` on macOS, and as a named pipe on
  Windows. A second start forwards its paths in a `trimark-open/1` UTF-8 message
  (max 64 KiB) and exits with code 0 without showing a window, while an empty
  path list only raises and activates the running window; the sender refuses
  messages the running instance would drop (a newline or NUL byte in a path, or
  a message exceeding 64 KiB), so that start opens the file itself instead of
  exiting. On start-up `listen()` takes a `QLockFile` next to the socket to
  serialise concurrent starts and probes the name with a short connect (200 ms):
  a live instance keeps its socket while the new process runs without the
  channel, and only an unanswered crash-leftover socket is removed and replaced.
  On the receiver, a stalled client is aborted and released after 2 s. Every
  received path is treated as untrusted input and validated with
  `MainWindow::canOpenExternally` (shared with drag and drop: absolute, not
  lexically rejected by `PathGuard`, existing regular Markdown file); the first
  valid file opens via the existing save-before-switch flow (including the
  save-failure dialog where Cancel keeps the current document and root) and
  switches the folder root when the file lies outside it, while invalid paths
  before it show a translated status-bar message naming the first rejected path.
  TriMark registers only as a candidate ("Open with", never changing the default
  association): macOS adds `resources/macos/Info.plist.in` (keeping Qt's default
  bundle keys plus `CFBundleDocumentTypes` for `net.daringfireball.markdown`
  with role `Editor` and rank `Alternate` and `UTImportedTypeDeclarations` for
  `md`, `markdown`, `mdown`), Linux updates `trimark.desktop` with
  `Exec=TriMark %F` and `MimeType=text/markdown;text/x-markdown;`, and Windows
  installer registry entries (`OpenWithProgids` /
  `Applications\TriMark.exe\SupportedTypes`) follow later with the installer
  script. New tests: `tst_openrequest`, `tst_singleinstance`,
  `tests/tools/test_open_with_registration.sh` (`test_open_with_registration`),
  plus new cases in `tst_mainwindow` and `tst_translations`.

### Changed

- Packaging layout (`windows-installer`, ADR 0006): all release packaging
  tooling now lives under `packaging/<platform>/` —
  `packaging/linux/build_appimage.sh` and `packaging/linux/trimark.desktop`,
  `packaging/macos/package-macos-dmg.sh`, and `packaging/windows/`
  (`trimark.iss.in`, `CMakeLists.txt`, `BuildInstaller.cmake`). `tools/` keeps developer tools only
  (`tools/render-app-icon.sh`). Both shell scripts derive the repository root
  from their own location and work from any working directory.
- Release preparation: the features `open-with`, `trash-symlinks`,
  `windows-installer` and `update-check` are archived under `docs/archive/`
  (released in 0.5.0, archived with `release: 0.5.0`).

### Fixed

- "Move to Trash" judges a symlink by its own location: trashing a link to the
  open document moves only the link and keeps the document and its unsaved
  changes; a link to a file outside the opened folder is moved instead of being
  silently ignored (#57).
- "New Markdown File" rejects names that Windows treats as a device name before
  a further dot or trailing spaces, such as `COM1.txt.md` or `CON .md` (#57).

## [0.4.0] - 2026-12-12

### Added

- macOS DMG (`macos-dmg`, ADR 0004): `tools/package-macos-dmg.sh` builds
  TriMark in Release from the current checkout (tests off; `--build-dir` and
  `--skip-build` choose or reuse the build tree), stages the bundle in a
  temporary folder and runs Qt's `macdeployqt` on the copy, so `TriMark.app`
  carries the Qt frameworks, the plug-ins, the WebEngine resources and
  translations and `QtWebEngineProcess.app`. Before signing, the script checks
  every Mach-O file and stops with the offending file and reference when it
  points outside the bundle and the system. The bundle is ad-hoc signed by
  default; `--sign` with a Developer ID signs the nested code from the inside
  out with the hardened runtime and a secure timestamp, and `--notarize`
  submits and staples the DMG through a `notarytool` keychain profile without
  storing credentials. The result is
  `dist/TriMark-<version>-macos-<arch>.dmg` with `TriMark.app`, an
  `/Applications` link, `LICENSE` and `THIRD_PARTY_NOTICES.md`, plus a
  `.sha256` file; `hdiutil verify` checks the image and `dist/` is ignored by
  git. `--help` describes every option and `--dry-run` prints the plan without
  creating anything. New test: `tests/tools/test_package_macos_dmg.sh`
  (registered with CTest on macOS) covers the options, the errors, the
  self-containment check, the DMG name, the ignored `dist/` and the
  documentation; the real ad-hoc run is shown in the pull request.

### Changed

- Release preparation: the features `app-icon`, `appearance`,
  `custom-colours`, `file-creation`, `file-deletion`, `macos-dmg` and
  `new-file-access` are archived under `docs/archive/` (released in 0.3.0 and
  0.4.0, archived with `release: 0.4.0`).
- The archived specs of `preview-polish` and `document-outline` now describe
  the implemented behaviour: a front matter toggle leaves the scroll position
  to the browser's scroll anchoring, a block-scalar indicator may carry
  indentation digits (`|2-`), and the outline starts in its "No document open"
  state on its own. `IMarkdownPreprocessor.hpp` documents the line-preserving
  contract of pre-processors.

## [0.3.0] - 2026-12-11

### Added

- README: Windows (MSVC) build section (#45) — Release build without tests
  with the Visual Studio generator (`-DBUILD_TESTING=OFF`,
  `--config Release`), executable path and Qt runtime deployment with
  `windeployqt`.

- Linux AppImage (#43): `build_appimage.sh` builds
  `TriMark-<version>-x86_64.AppImage` with linuxdeploy and
  linuxdeploy-plugin-qt (Qt from `QT_ROOT`, default `~/Qt/6.12.0/gcc_64`) and
  installs `trimark.desktop` and the app icons (16–512 px, SVG). The AppImage
  bundles the Wayland platform plugin and the `wayland-egl` integration and
  starts natively under Wayland; under X11/XWayland it sets
  `QTWEBENGINE_CHROMIUM_FLAGS=--disable-gpu-compositing` to avoid the
  QtWebEngine GBM abort. User-set values take precedence.

- Custom colours (`custom-colours`): the Preferences dialog has a "Colours"
  group with separate "Preview" and "Source editor" groups. Each offers a
  background and a text colour picker, shows the chosen `#rrggbb` value or
  "Default", and resets both colours with one button; the other panel keeps its
  colours. The preview derives links, inline code and code blocks, table and
  heading borders, block quotes and the muted front matter text from the two
  colours, keeps every derived text colour at 4.5:1 and borders at 1.5:1, paints
  the whole page including the scrollbar scheme and never flashes the theme
  background. The source editor sets background, text, selection and cursor and
  keeps selection text at 4.5:1; without custom colours it uses the inherited
  system palette, and a system light/dark switch still reaches it. Changes
  apply immediately without re-rendering and keep the scroll position. The
  dialog warns when the effective pair is below 4.5:1 and still applies it. The
  four values persist under `colours/*`; an invalid stored value counts as
  unset. The preview gains no capability: the Content-Security-Policy is
  unchanged, the colours travel as validated `#rrggbb` strings through a new
  read-only bridge property `colours` and are checked again in `preview.js`.
  New tests: `tst_colourscheme` with the colour grid, plus new cases in the
  preview, source editor, settings, preferences, main window and translation
  suites.
- Appearance (`appearance`): the Preferences dialog has a "Source editor" group
  that sets the editor font size between 8 and 32 pt (suffix " pt"). It applies
  immediately, keeps the text cursor and the scroll position, never changes the
  preview font size, and persists under `editor/fontSizePt`; an unset or invalid
  stored value uses the platform's fixed-width font size again. The setting is
  applied when the window starts and on every change.
- New file (`file-creation`): File → "New Markdown File…" (Ctrl+N, Cmd+N on
  macOS) asks for a name and creates an empty Markdown file in the folder
  selected in the Explorer — the folder itself, the folder of the selected file,
  or the opened root when nothing is selected. ".md" is appended unless the name
  already ends in ".md" or ".markdown" (case-insensitive). Empty names, path
  separators, `.`/`..`, the characters `: * ? " < > |` and control characters are
  refused with a message, and the dialog can be retried or cancelled. An
  existing file is never overwritten (`QIODevice::NewOnly`), and a file-system
  error is reported with the system's message. Afterwards the file is selected
  in the Explorer and opened exactly like an Explorer click, so unsaved changes
  of the previous document are handled as on every file switch. The status bar
  shows "TriMark <version>" permanently, next to temporary messages. New tests:
  `tst_filecreation` and `tst_explorerwidget`, plus new cases in the main window
  and translation suites.
- New file access (`new-file-access`): the "New Markdown File" action is the
  first button in the toolbar, with its own icon that follows the light/dark
  palette, and the Explorer's file tree has a right-click context menu with
  "New Markdown File…". The context entry creates the file in the clicked
  folder, the folder of a clicked file, or the opened root when no entry is hit;
  a right click opens no file. The toolbar button and the context entry share
  the unchanged `file-creation` flow (`createNewMarkdownFileIn`): name rules,
  retry and cancel, no overwriting, error messages, and selecting and opening
  the new file. A folder that became stale while the menu was open is ignored.
  New tests: `tst_iconprovider` and `tst_explorerwidget`, plus new cases in the
  main window and translation suites.
- File deletion (`file-deletion`): a right click on a file in the Explorer offers
  "Move to Trash" behind a separator; a folder row and empty space keep the
  folder-only menu. Choosing it asks for confirmation with the file's name and
  warns when the file is the open document with unsaved changes; Cancel is the
  default and the Escape action. Confirming moves the file to the system trash,
  so it can be restored — TriMark never deletes a file permanently, and a
  platform without a trash or a failed move shows the system's message while the
  file, the open document and its unsaved changes stay untouched. When the
  trashed file was the open document, TriMark closes it: editor, preview and
  "Contents" become empty, Save, Save As and Reload are disabled, the title names
  no file, and neither the pending auto save nor a late watcher or render result
  recreates the file or reopens the document. While a save or a load of that
  document runs, the entry only says so in the status bar. New tests:
  `tst_filetrash`, plus new cases in the document manager, explorer, main window
  and translation suites; the real system trash is only exercised with
  `TRIMARK_TEST_REAL_TRASH=1`.
- Application icon (`app-icon`): TriMark now shows its own icon in the Dock, in
  the task bar, in the window title bar and in the app bundle instead of the
  platform's generic placeholder. The chosen design is a dark rounded square
  with the three panels (Explorer, Preview, Source) and a blue "MD" badge. The
  SVG master with its SPDX header and every derived file are committed under
  `resources/app-icon/`: PNG sizes from 16 to 512 px for the window icon, a
  `.ico` with 16 to 256 px, the macOS `.icns` and the Windows resource script.
  `tools/render-app-icon.sh` regenerates them from the master, so a normal build
  needs no icon tool. On macOS the bundle names `trimark.icns` in
  `CFBundleIconFile` and carries it in `Contents/Resources`; on Windows the
  executable embeds `trimark.ico` through `trimark.rc`; on every platform the
  window icon is set once at start-up from the bundled PNG sizes. New cases in
  `tst_iconprovider` (bundled sizes, SVG master, ICO directory, macOS bundle,
  icon size list) and in the main window suite.

### Changed

- Appearance (`appearance`): the theme preference (System, Light, Dark) now
  applies to the whole TriMark window — Explorer, Contents, source editor,
  menus, toolbar and dialogs — instead of the preview only. Light and Dark are
  requested through `QStyleHints::setColorScheme`; platforms that ignore the
  request (some Linux themes and the offscreen test platform) get a complete
  light or dark application palette. "System" follows the operating system
  again, including later switches, and removes a forced palette or colour
  scheme TriMark set itself. The preview and the source editor keep their custom
  colours per panel, and a partially set editor choice takes only its missing
  colour from the chosen theme. New tests: `tst_applicationappearance`, plus new
  cases in the main window, preferences, source editor, settings and
  translation suites.

## [0.2.0] - 2026-12-11

### Added

- Document outline (`document-outline`): the Explorer panel has the tabs
  "Files" and "Contents". "Contents" shows the H1–H6 headings of the open
  document in document order as a tree, derived from the same cmark-gfm AST
  pass that renders the preview (ATX and setext headings, also in lists and
  block quotes; no `#` lines from code blocks and no front matter). Activating
  an entry — click or Enter — scrolls the preview to the heading and the source
  editor to its line without taking the keyboard focus out of the outline.
  Ctrl+7 and Ctrl+8 select the tab from the View menu, and `explorer/tab`
  remembers the choice (default and fallback: Files). Every heading now carries
  the stable GitHub-style anchor `user-content-<slug>` (lower case, punctuation
  dropped, spaces to hyphens, duplicates `-1`, `-2`, …), so in-page links work.
  The bridge gains only the read-only property `scrollTarget` (sequence plus
  anchor, with a notify signal); the page looks the id up with `getElementById`,
  scrolls only for a new sequence, and a re-created bridge keeps working without
  re-subscription. Duplicate headings whose own slug ends in a number keep unique
  ids (`# Foo`, `# Foo 1`, `# Foo` becomes `foo`, `foo-1`, `foo-2`), and one
  click or Enter activates a heading exactly once on every platform style. The
  front matter pre-processor now keeps the line count by replacing the block
  with empty lines, so outline line numbers stay correct; the rendered HTML is
  unchanged.
- Front matter support (`preview-polish`): a document whose first line is
  exactly `---` and that later has a `---` or `...` line has YAML front matter.
  The new built-in `FrontmatterExtension` removes the block before cmark-gfm
  sees it (no more stray horizontal rule and setext heading) and puts an escaped
  `<details>` block in front of the rendered body: a collapsed "Front matter"
  summary, a table of top-level `key: value` pairs (matching quotes stripped)
  and every other line verbatim in a monospace block. Front matter is never
  interpreted, the source text and the saved file are unchanged, and all text
  is HTML-escaped, so `<script>` or `<img onerror=…>` stays plain text.
- Preview typography: a new bundled stylesheet `resources/preview/preview.css`
  sets the content in a centred column of at most 860 px with 32 px side margins
  (16 px on narrow panels) and a 15 px base size; headings, code, tables and
  both GitHub themes scale with it.
- Preview preferences: a "Preview" group in the Preferences dialog sets the
  base font size (12–24 px, default 15) and the front matter display (Collapsed,
  the default, or Hidden). Both apply to the open preview immediately without
  re-rendering and keep the scroll position; they persist under
  `preview/fontSizePx` and `preview/frontmatter`, and invalid stored values fall
  back to the defaults. The page reads them from two new read-only
  `PreviewBridge` properties (`fontSize`, `showFrontmatter`), which are
  re-applied when the bridge is re-created. The Content-Security-Policy is
  unchanged.
- `tst_frontmatter` for the detection edge cases (no closing delimiter, `---`
  not on the first line, `...` as closing line, empty front matter, CRLF after
  `TextCodec` normalisation, quoting, nested lines) and the escaping of
  generated text, plus new cases in the preview, main window, settings,
  preferences and translation suites.

### Fixed

- Dark preview theme: the page background, the area around the content column
  and the scrollbars now follow the theme instead of staying white. Theme-bound
  page stylesheets set the GitHub canvas colour and colour scheme on `:root`
  and `QWebEnginePage::setBackgroundColor` paints the same colour before the
  page loads, so no white frame appears and no white flash appears while the
  page loads or the theme switches. The body also drops Chromium's default
  margin, so the background fills the whole panel.

## [0.1.0] - 2026-12-10

### Added

- arc42 architecture documentation (`docs/arc42.md`) with diagrams generated
  from D2 and Structurizr sources under `docs/architecture/`; `render.sh`
  re-creates the committed SVGs.
- Persistence feature `mvp-reader-4-persistence`: `DocumentManager::save` and
  `saveAs` write atomically through `QSaveFile` on a one-thread pool, re-hash
  the file before writing (`SaveMode` Auto/Explicit/KeepMine), refuse read-only
  documents and only clear dirty when the saved revision is still current.
- `AutoSaveController` with the delay from `editor/autosaveDelayMs` (default
  2 s), pause on conflicts and deleted files, and resume after a successful
  save, Save As, reload or "Keep my version".
- `QFileSystemWatcher` integration with hash-based self-change detection: own
  saves are ignored, external changes reload or open one conflict dialog
  ("Reload from disk" / "Keep my version" / "Cancel", where Cancel is the
  default and the Escape button and leaves a persistent status note), deleted
  files keep the content and pause auto save. A file that exists but cannot be
  read is no longer reported as deleted.
- File → Save and Save As with `QKeySequence::Save`/`SaveAs`, `.md` suffix
  normalisation, root switch and title updates; switching files and quitting
  save first and offer "Save As…" / "Discard changes" / "Cancel" when the save
  fails. Reload keeps its discard question. A suffix appended after the Save As
  dialog confirms "Replace <file>?" (default Cancel) before overwriting.
- Save races are closed: a pending switch or quit saves again when text arrived
  during a running save, a load invalidates stale save outcomes and refuses
  saves while it runs, switches and quits use the auto-save mode (a removed file
  is never recreated), a conflict found only by the pre-save check pauses auto
  save and offers the dialog, and only one modal dialog is open at a time. While
  a load is pending the editor is read-only, switches and quits save nothing of
  the document being replaced, watcher results that arrive during a dialog are
  re-evaluated after it closes, and a failed save never re-opens its dialog from
  a queued second save.
- Drag & drop of exactly one local Markdown file anywhere on the window,
  forwarded by the source editor (which refuses URL insertion) and the preview,
  including the web view's internal focus proxy; a file outside the root makes
  its folder the new root.
- Complete German translation (`i18n/trimark_de.ts`), `Application` installs the
  TriMark and Qt translators for the system locale with English as fallback;
  `i18n/trimark_en.ts` holds plural forms only.
- Qt Test suites for auto save, the save/watch/conflict behaviour of
  `DocumentManager`, the save, drop and quit paths of the main window, and the
  completeness and installation of the translations.
- README platform notes for file watching on macOS, Linux, Windows and network
  file systems.

- Layout feature `mvp-reader-3-layout`: `LayoutState` with `PanelId`,
  `LayoutMode`, per-panel sizes and pure `visiblePanels`, `swapPreviewSource`,
  `withMode`, `defaultLayout` and order validation functions (`trimark_core`).
- `LayoutManager` (`trimark_ui`) that arranges the existing panel widgets with
  `QSplitter::insertWidget` without recreating them, hides panels per mode and
  restores each panel's own size; layout actions form one exclusive
  `QActionGroup`.
- File (Open Folder, Reload, Exit), View (single, two and three panel, Swap,
  Reset Layout), Settings (Preferences) and Help (About) menus plus a toolbar,
  with the shortcuts of the shared architecture and platform fallbacks
  (Refresh plus Ctrl+R, Ctrl+1 to Ctrl+6).
- `SettingsManager` (`trimark_core`) as the only `QSettings` user: typed getters
  and setters, validated reads, injected backend; window geometry, maximized
  state, layout, last folder, theme, auto-save delay and preview debounce.
- `PreferencesDialog` for panel order, theme, auto-save delay (500–60000 ms) and
  preview debounce (300–500 ms) with immediate effect, and `AboutDialog` with
  the TriMark, Qt and cmark-gfm versions and the third-party notices as a Qt
  resource.
- `IconProvider` backed by a `QIconEngine` that renders TriMark's own SVGs from
  `resources/icons/` with `currentColor` substituted from the palette at paint
  time and the requested device pixel ratio.
- Extension commands registered in `ExtensionRegistry` appear as actions in an
  "Extensions" menu.
- Reload, Exit and closing the window ask "Discard unsaved changes…?" with
  Cancel as the default; the confirmation is injectable, so tests never block.
- Qt Test suites for layout state, layout manager, settings manager,
  preferences dialog, icon provider and the extended main window (layout,
  menus, shortcuts, About, extension menu, preferences, confirmation, session
  restore).

- Three-panel MVP main window (`Explorer | Preview | Source`) with an
  "Open Folder" action and the `Application` composition root.
- `ExplorerWidget` and `MarkdownFileFilterProxy`: asynchronous folder opening,
  Markdown-only filter (`.md`, `.markdown`, `.mdown`, case-insensitive) and
  directories before files.
- `SourceEditorWidget` that emits `textEdited` only for user edits.
- Live preview (`PreviewWidget`, `PreviewPage`, `PreviewSchemeHandler`,
  `PreviewBridge`) with its own off-the-record Qt WebEngine profile, a
  one-time shell load, body replacement through QWebChannel, preserved scroll
  position and safe external link handling.
- `trimark:` URL scheme registered before `QApplication`: `trimark://app`
  serves an exact resource allowlist, `trimark://doc/img` re-checks
  `ResourcePolicy` against the current document directory.
- Preview CSP in `shell.html` and hardened `QWebEngineSettings`.
- `ThemeManager` (system/light/dark) and the `GithubThemeAssets` extension that
  provides the vendored github-markdown-css 5.9.0 light and dark sheets.
- `resources/licenses/THIRD_PARTY_NOTICES.md` with the github-markdown-css
  (MIT), cmark-gfm (BSD-2-Clause) and Qt (LGPLv3) notices.
- Qt Test suites for the filter proxy, source editor, scheme handler, preview
  page, preview widget, theme manager and main window wiring; WebEngine suites
  run headless through CTest.
- `trimark_core` static library with the GUI-free core of the
  `mvp-reader-1-core` feature: `Document`, `TextCodec`, `DocumentManager` (load only),
  `MarkdownRenderer`, `LocalUrlRewriter`, `PreviewUrl`, `PathGuard`, `ResourcePolicy`,
  `LinkPolicy`, `RenderPipeline` and `RenderScheduler`.
- `trimark_extensions` static library target for built-in extensions.
- Extension interfaces (`IMarkdownPreprocessor`, `IHtmlPostprocessor`,
  `IPreviewAssetProvider`, `Command`) and `ExtensionRegistry` with immutable
  `shared_ptr` pipeline snapshots.
- GitHub-Flavored Markdown rendering with cmark-gfm: tables, strikethrough,
  task lists, autolinks and tagfilter, with safe mode and the mandatory AST URL
  rewriting pass.
- Asynchronous document loading on a private worker thread with SHA-256 disk
  hashes, UTF-8 BOM and line-ending preservation, and read-only handling for
  invalid UTF-8.
- Debounced off-thread render scheduling with a generation counter that drops
  superseded results.
- Qt Test suites for text codec, document manager, Markdown renderer, URL
  rewriter, resource policy, link policy, render scheduler and extension
  registry; CTest integration with `QT_QPA_PLATFORM=offscreen`.
- Project README with build, test and optional Conan instructions.

### Known limitations

- Only macOS (Apple Clang, Qt 6.12.1) has been built and tested. Linux and
  Windows builds follow in PR #16, which found that two tests use a Qt 6.12-only
  `QDragEnterEvent` constructor although Qt 6.10 is the minimum.
- No installers yet.

---
feature: open-with
status: draft
archive-after:
touches:
  - src/main.cpp
  - src/app/**
  - src/ui/**
  - src/CMakeLists.txt
  - CMakeLists.txt
  - resources/macos/**
  - trimark.desktop
  - i18n/**
  - tests/**
  - README.md
  - CHANGELOG.md
  - docs/arc42.md
  - docs/architecture/**
---

# Tech Spec — Open Markdown files with TriMark from the file manager (`open-with`)

## Kontext

PRD: `docs/prd/open-with.md`; decision: ADR 0005. Existing: `MainWindow::requestOpenFile(path, switchRootIfOutside)` with the switch flow (pending edits are saved first, a failed save asks Save As / Discard / Cancel; pending action, rule 11), `performOpen` switches the root to the file's folder when the file is outside; the drop handler (`MainWindow`, ~line 1000) already validates "one local, existing Markdown file" and calls `requestOpenFile(path, true)`. `Application` restores the last folder in its constructor. `main.cpp` ignores `argv`. Markdown suffixes: `md`, `markdown`, `mdown` (`LinkPolicy`), `hasMarkdownSuffix` in `MainWindow`.

## Architektur

Everything new lives in the composition root `src/app` (`trimark_app`), the only target that links `Qt6::Network`; `core` and `widgets` stay unchanged, `ui` gets one public entry point.

**`app/OpenRequest.{hpp,cpp}`** — pure, Qt Core only:
- `QStringList filePathsFromArguments(const QStringList& arguments, const QString& workingDirectory)`: skips `arguments[0]`, ignores arguments starting with `-` (Qt and platform options such as `-psn_…` on old macOS), resolves relative paths against `workingDirectory`, returns absolute, cleaned paths in order. No file-system access.
- `QByteArray encodeOpenMessage(const QStringList& paths)`: `"trimark-open/1\n"` + each path + `"\n"`, UTF-8.
- `std::optional<QStringList> decodeOpenMessage(const QByteArray& message)`: `std::nullopt` if larger than `kMaxOpenMessageBytes` (64 KiB), not ending with `\n` (cut short), not valid UTF-8, or the first line is not exactly `trimark-open/1`; otherwise the non-empty following lines. A path containing `\0` makes the whole message invalid.

**`app/SingleInstance.{hpp,cpp}`** — `QObject`, Qt Network:
- `explicit SingleInstance(QString serverName, QObject* parent = nullptr)`; `static QString defaultServerName()`: `"trimark-"` + first 16 hex chars of SHA-256 over `organizationDomain + "/" + applicationName + "/" + user`, user from `qEnvironmentVariable("USER")`, else `"USERNAME"`, else empty.
- `bool forwardToRunning(const QStringList& paths, int timeoutMs = 1000)`: `QLocalSocket::connectToServer`; not connected within the timeout → `false`. Connected → write `encodeOpenMessage(paths)`, `waitForBytesWritten`, `disconnectFromServer` → `true`. Runs before `Application` exists, so the blocking waits never block a visible GUI.
- `bool listen()`: `QLocalServer` with `setSocketOptions(UserAccessOption)`; on `AddressInUseError` (stale socket after a crash: `forwardToRunning` just failed to connect) → `QLocalServer::removeServer(name)` and one retry. Failure → `qWarning` with the error string, return `false`; TriMark keeps running without the channel.
- Per connection (asynchronous, GUI thread): append `readyRead` data to a per-socket buffer; above `kMaxOpenMessageBytes` → `abort()` and drop; on `disconnected` → `decodeOpenMessage`; valid → emit `openRequested(QStringList paths)`. A `QTimer` (2 s) per connection aborts a client that never closes. Sockets are `deleteLater`'d.

**`Application`** (composition root):
- `void openFiles(const QStringList& paths)`: `mainWindow_->openExternalFiles(paths)` and `mainWindow_->bringToFront()`.
- Installs itself as event filter on `qApp` in the constructor: `QEvent::FileOpen` → `openFiles({ static_cast<QFileOpenEvent*>(event)->file() })`, event consumed (`return true`). On macOS this covers launch and running; on other platforms the event never comes.

**`MainWindow`** (ui):
- `void openExternalFiles(const QStringList& paths)` (public): the first path that passes `canOpenExternally` goes to `requestOpenFile(path, true)`; paths before it that fail produce one status-bar message for the first failure: `tr("Cannot open \"%1\": not an existing Markdown file.")` (5 s). Empty list → nothing.
- `[[nodiscard]] static bool canOpenExternally(const QString& path)`: absolute, not `PathGuard::isLexicallyRejected`, existing regular file, `hasMarkdownSuffix`. The drop handler uses it too (one rule for both paths; its messages stay).
- `void bringToFront()`: `showNormal()` if minimized, `raise()`, `activateWindow()`.

**`main.cpp`**:
```
QApplication app{argc, argv};  … names …
const QStringList paths = app::filePathsFromArguments(QCoreApplication::arguments(), QDir::currentPath());
app::SingleInstance instance(app::SingleInstance::defaultServerName());
if (instance.forwardToRunning(paths)) { return 0; }
instance.listen();
app::Application application;
QObject::connect(&instance, &app::SingleInstance::openRequested, &application, &app::Application::openFiles);
application.show();
application.openFiles(paths)   // only if !paths.isEmpty(); after show(), so the restored layout is applied first
return QApplication::exec();
```
`Application` keeps restoring the last folder; `requestOpenFile(path, true)` then switches the root only when the file is outside it.

**Registration**:
- `resources/macos/Info.plist.in`: copy of Qt 6.12's `Info.plist.app.in` (all keys and `${MACOSX_BUNDLE_*}` placeholders kept) plus `CFBundleDocumentTypes` (one entry: `CFBundleTypeName` "Markdown document", `CFBundleTypeRole` `Editor`, `LSHandlerRank` `Alternate`, `LSItemContentTypes` [`net.daringfireball.markdown`]) and `UTImportedTypeDeclarations` (`UTTypeIdentifier` `net.daringfireball.markdown`, `UTTypeConformsTo` [`public.plain-text`], `UTTypeDescription` "Markdown document", `UTTypeTagSpecification` `public.filename-extension` [`md`, `markdown`, `mdown`], `public.mime-type` [`text/markdown`]). `src/CMakeLists.txt` sets `MACOSX_BUNDLE_INFO_PLIST` to it.
- `trimark.desktop`: `Exec=TriMark %F`, `MimeType=text/markdown;text/x-markdown;`.
- `CMakeLists.txt`: `Network` added to the Qt components; `trimark_app` links `PRIVATE Qt6::Network`.

## Schnittstellen

- Command line: `TriMark [file …]`.
- Local socket `defaultServerName()`, message `trimark-open/1\n<abs path>\n…`, at most 64 KiB, one message per connection, client closes.
- `Application::openFiles(QStringList)`, `MainWindow::openExternalFiles(QStringList)`, `MainWindow::bringToFront()`, `MainWindow::canOpenExternally(QString)`.

## Datenmodell

None. No settings are added.

## Umsetzung der Akzeptanzkriterien

| AC | Implementation | Test |
|---|---|---|
| AC-1 | `filePathsFromArguments`, `main.cpp`, `openExternalFiles`, `canOpenExternally` | `tst_openrequest` (argv[0] skipped, options ignored, relative → absolute, order kept); `tst_mainwindow` (outside root → root switches, file selected and loaded; inside root → root kept; first Markdown of several; missing and `.txt` → nothing opened, status message names the file) |
| AC-2 | `Application` event filter | `tst_mainwindow` (`QCoreApplication::sendEvent(qApp, QFileOpenEvent)` opens the file; non-Markdown ignored) |
| AC-3 | `SingleInstance`, `main.cpp`, `bringToFront` | `tst_singleinstance` (unique test server name: `forwardToRunning` without server → false; with a listening instance → true and `openRequested` carries the paths; empty list → `openRequested({})`); `tst_mainwindow` (`Application::openFiles` raises/activates: window visible, not minimized, also with an empty list) |
| AC-4 | existing `requestOpenFile` flow (save before switch, save-failure dialog; the root switches only in `performOpen`, after the save) | `tst_mainwindow` (dirty document + `openExternalFiles`: edits saved, then the file opens; failed save + Cancel keeps document and root; Discard opens the new file) |
| AC-5 | `decodeOpenMessage`, buffer limit, timeout, `canOpenExternally`, stale-socket retry | `tst_openrequest` (wrong magic, > 64 KiB, invalid UTF-8, `\0` → nullopt); `tst_singleinstance` (oversized and garbage clients → no signal; on Unix a stale socket file at the server path does not stop `listen`); `tst_mainwindow` (relative and lexically rejected paths open nothing) |
| AC-6 | `Info.plist.in`, `trimark.desktop` | `tests/tools/test_open_with_registration.sh` (CTest; macOS: `plutil -extract` on the built bundle's `Info.plist` for the document type, rank, role, UTI extensions and the kept Qt keys; all platforms: `trimark.desktop` keys, `desktop-file-validate` if installed) |
| AC-7 | `tr()` | `tst_translations` |
| AC-8 | README, arc42 | review |

Each test function carries `// open-with AC-<n>: …` (shell: `# open-with AC-<n>: …`) in the line directly above it.

## Sicherheit

Paths from the socket and the command line are untrusted: validated by `canOpenExternally` (absolute, `PathGuard`, existing regular file, Markdown suffix) before any read; nothing is executed or written. The socket is per user (`UserAccessOption`, user-specific name), local only, size- and time-limited. The preview capabilities and CSP are unchanged.

## Offene Punkte

- Windows installer entries (`OpenWithProgids`, `Applications\TriMark.exe\SupportedTypes`): follow-up with the installer script (ADR 0005, decision 4).

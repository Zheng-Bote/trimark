---
feature: update-check
status: archived
archive-after:
touches:
  - src/core/UpdateInfo.hpp
  - src/core/UpdateInfo.cpp
  - src/core/SettingsManager.hpp
  - src/core/SettingsManager.cpp
  - src/app/UpdateChecker.hpp
  - src/app/UpdateChecker.cpp
  - src/app/Application.hpp
  - src/app/Application.cpp
  - src/main.cpp
  - src/ui/MainWindow.hpp
  - src/ui/MainWindow.cpp
  - src/ui/PreferencesDialog.hpp
  - src/ui/PreferencesDialog.cpp
  - src/CMakeLists.txt
  - tests/**
  - i18n/trimark_de.ts
  - README.md
  - CHANGELOG.md
  - docs/arc42.md
  - docs/architecture/**
release: 0.5.0
---

# Tech Spec — Check for a newer release (`update-check`)

## Kontext

PRD `docs/prd/update-check.md`; ADR 0007 (accepted): GitHub REST API, `QNetworkAccessManager` in `app`, parsing in `core`, fixed URL for the click, opt-out preference, at most once per 24 h, silent failure.

## Architektur

**core — `UpdateInfo` (QtCore only).**
- `inline constexpr` URLs: `kLatestReleaseApiUrl` = `https://api.github.com/repos/Zheng-Bote/trimark/releases/latest`, `kLatestReleasePageUrl` = `https://github.com/Zheng-Bote/trimark/releases/latest`; `kMaxReleaseResponseBytes` = 256 KiB; `kUpdateCheckInterval` = 24 h.
- `std::optional<QVersionNumber> latestReleaseVersion(const QByteArray& json)`: size limit, `QJsonDocument` object, `draft`/`prerelease` must not be `true`, `tag_name` must match the whole of `v?(0|[1-9][0-9]{0,5})\.(0|[1-9][0-9]{0,5})\.(0|[1-9][0-9]{0,5})` (`QRegularExpression::anchoredPattern`; a trailing newline is rejected).
- `bool isNewerVersion(const QVersionNumber& candidate, const QVersionNumber& running)`.
- `bool isUpdateCheckDue(const QDateTime& lastAttempt, const QDateTime& now)`.

**core — `SettingsManager`.** `checkForUpdates()` (default `true`; an unreadable stored value also counts as `true`, the documented default of ADR 0007), `lastUpdateCheck()` (`QDateTime`, invalid if unset or unparsable; stored as ISO 8601 UTC), `latestKnownVersion()` (`QVersionNumber`, null if unset or not `x.y.z`), with setters.

**app — `UpdateChecker` (QObject).** Owns a `QNetworkAccessManager`. `explicit UpdateChecker(const QUrl& url, QObject* parent = nullptr)` (production passes `kLatestReleaseApiUrl`; `setUrl` lets tests point it at a local `http://127.0.0.1` server). `start()`: one GET with the headers of AC-3, `setTransferTimeout(10000)`, `RedirectPolicyAttribute = NoLessSafeRedirectPolicy`; reads in `readyRead` and aborts above the size limit; on `finished` emits `finished(std::optional<QVersionNumber>)` (nullopt for any error, HTTP status other than 200, or a parse failure; info log with the reason). A second `start()` while running does nothing. The destructor aborts a running reply. `Qt6::Network` stays private to `trimark_app`.

**app — `Application`.** `startUpdateCheck(const QDateTime& now = QDateTime::currentDateTimeUtc())`, called once from `main()` after `show()` via `QTimer::singleShot(0, …)` (never from `show()`, so no test reaches the network):
1. Preference off → return.
2. Stored `latestKnownVersion` newer than `core::applicationVersion()` → `mainWindow_->setAvailableUpdate(version)`.
3. Not due → return. Else store `lastUpdateCheck = now` and `checker_->start()`.
4. On a version: store it as `latestKnownVersion`; if newer → `setAvailableUpdate`.
`MainWindow::checkForUpdatesChanged(bool)` (from the dialog) → store; off → `setAvailableUpdate({})`; on → run `startUpdateCheck()` (shows the stored version; requests only if due).

**ui — `MainWindow`.** A flat `QToolButton` `updateButton` (auto-raise, `Qt::StrongFocus`, tooltip "Open the latest release in the browser"), added as permanent status-bar widget before `versionLabel`, hidden by default. `setAvailableUpdate(const QString& version)`: empty → hide; else text `tr("Version %1 available")`, show. Click → `urlOpener_(QUrl(kLatestReleasePageUrl))`; `using UrlOpener = std::function<void(const QUrl&)>`, default `QDesktopServices::openUrl`, `setUrlOpener` for tests. Signal `checkForUpdatesChanged(bool)` re-emitted from the dialog.

**ui — `PreferencesDialog`.** Group "Updates" with the checkbox `checkForUpdatesCheck` "Check for updates at start"; `setCheckForUpdates(bool)` (signals blocked), `checkForUpdates()`, signal `checkForUpdatesChanged(bool)`. `MainWindow::createPreferencesDialog` sets it from the settings.

## Schnittstellen

External: one HTTPS GET to the GitHub REST API (ADR 0007). Internal: as above.

## Datenmodell

Settings keys `updates/checkAtStart` (bool), `updates/lastCheck` (ISO 8601 UTC string), `updates/latestVersion` (`x.y.z`).

## Umsetzung der Akzeptanzkriterien

| AC | Test |
|---|---|
| AC-1 | `tst_updateinfo` (valid tags with and without `v`, malformed, extra parts, leading zeros, draft/prerelease, not an object, size limit, comparison) |
| AC-2 | `tst_updateinfo` (due logic); `tst_settingsmanager` (round trip, invalid values) |
| AC-3 | `tst_updatechecker` (local HTTP server: headers, version emitted, second start ignored, destructor during a stalled request) |
| AC-4 | `tst_updatechecker` (button hidden by default, text, click and Space open the fixed URL via the injected opener, `StrongFocus`; stored newer version shown without a request; due check shows and stores a newer one; equal or older version shows nothing) |
| AC-5 | `tst_updatechecker` (HTTP 403, 404, invalid JSON, oversize body, refused connection → nullopt) |
| AC-6 | `tst_preferencesdialog` (checkbox default, silent setter, signal); `tst_updatechecker::preferenceOffSendsNothingAndHidesTheEntry` (off: no request, hidden; on: stored version shown; off again: hidden) |
| AC-7 | `tst_translations::germanTranslatesUpdateCheckStrings` |
| AC-8 | `tests/tools/test_update_check_docs.sh` |

## Sicherheit

The response is untrusted: size-limited, parsed strictly, only a version number survives. The opened URL is a constant. No credentials, no cookies (`QNetworkAccessManager` without cookie jar use), HTTPS only, no downgrade on redirect.

## Offene Punkte

None.

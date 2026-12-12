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

# PRD — Check for a newer release (`update-check`)

## Problem

Users learn about a new TriMark release only by visiting GitHub. The status bar already shows the running version. Requested by the owner on 2026-12-12; decision in ADR 0007 (accepted).

## Ziel

After start, TriMark checks in the background whether a newer release exists and, if so, says so in the status bar; a click opens the latest release in the default browser.

## Nutzer

Everyone running TriMark from a release package.

## Umfang

- Asynchronous check of the GitHub releases API at most once per 24 hours, after the window is shown.
- A status-bar entry "Version X.Y.Z available" next to the version; a click opens the latest release page.
- The preference "Check for updates at start" (default on).

## Nicht-Ziele

- Downloading or installing an update; release notes in the app.
- Pre-releases or drafts; a manual "Check now" command.
- Any other network access.

## Akzeptanzkriterien

- **AC-1** The version of the latest release is read only from `tag_name` (`v1.2.3` or `1.2.3`) of a JSON object; anything else (no object, missing or malformed tag, extra parts, a draft or pre-release flag set, more than 256 KiB) counts as "no update known". A version is newer only if it is greater than the running version.
- **AC-2** A check is due when none was attempted yet, the last attempt is at least 24 hours ago, or its time lies in the future; otherwise no request is sent. The attempt time and the newest version seen are stored in the settings.
- **AC-3** With the preference on and a check due, TriMark sends one asynchronous GET with `Accept: application/vnd.github+json` and `User-Agent: TriMark/<version>`, a 10 s transfer timeout and redirects to HTTPS only; start-up, editing and quit are never blocked, and a request in flight at quit is aborted.
- **AC-4** When a newer version is known (from this check or stored from an earlier one), the status bar shows "Version X.Y.Z available" next to the version; it can be clicked and reached with the keyboard and opens `https://github.com/Zheng-Bote/trimark/releases/latest` in the default browser. Nothing from the response other than the version number is shown or opened.
- **AC-5** Offline, timeout, an HTTP error (rate limit included) or an invalid answer show nothing and change nothing visible.
- **AC-6** Preferences offer "Check for updates at start" (default on). Switched off, no request is sent and the status-bar entry is hidden; switched on again, a stored newer version shows again.
- **AC-7** The new strings are translated into German.
- **AC-8** README (behaviour, privacy note, how to switch it off), arc42 (ADR 0007, building blocks, external interface GitHub) and CHANGELOG describe the feature.

---
status: accepted
date: 2026-12-12
supersedes: []
references: [docs/adr/0002-tech-stack.md, docs/adr/0005-open-with-single-instance.md, docs/prd/update-check.md, docs/design/update-check.md, constitution.md]
---

# ADR 0007 — Checking GitHub for a newer release

## Kontext

The status bar shows the running version (feature `file-creation`). On 2026-12-12 the owner asked that TriMark checks asynchronously after start whether a newer release exists, shows it in the status bar, and opens the latest release in the default browser on a click. The owner decided: the check can be switched off in the preferences (default on) and runs at most once per 24 hours. Until now TriMark opens no network connection at all (ADR 0005 uses a local socket only), so this is the first outgoing internet access and a new external interface.

## Entscheidung

1. **Source.** One unauthenticated HTTPS `GET https://api.github.com/repos/Zheng-Bote/trimark/releases/latest` with `Accept: application/vnd.github+json` and `User-Agent: TriMark/<version>`. No token, no cookies, no other data than what HTTPS itself carries (the IP address, the user agent). GitHub's "latest" excludes drafts and pre-releases. The documented REST API is chosen over reading the redirect of the web page `…/releases/latest`, which has no published limit but is not a documented interface (owner's decision, 2026-12-12). Unauthenticated API calls are limited to 60 per hour per IP address; with at most one check a day this limit only matters behind an address shared by many users, where a refused check fails silently and is retried the next day.
2. **Transport in `app`.** `QNetworkAccessManager` (Qt Network, already part of the stack since ADR 0005) in a new `app::UpdateChecker`; `Qt6::Network` stays linked by `trimark_app` only. Asynchronous (constitution, Architecture rule 4), 10 s transfer timeout, redirects only to HTTPS (`NoLessSafeRedirectPolicy`), at most 256 KiB read; TLS from Qt's platform backend (Schannel on Windows, Secure Transport on macOS, the system OpenSSL on Linux).
3. **Untrusted response, logic in `core`.** A QtCore-only `core::UpdateInfo` parses the JSON (`tag_name` as `v<major>.<minor>.<patch>` or without `v`) and compares it with the running version using `QVersionNumber`. Anything malformed means "no update known". Nothing from the response is shown except the parsed version number, and nothing from it is opened: the click opens the fixed URL `https://github.com/Zheng-Bote/trimark/releases/latest` through `QDesktopServices::openUrl`.
4. **When.** Only if the preference "Check for updates at start" is on (default on) and the last successful or failed attempt is more than 24 hours ago; the time of the attempt and the newest version seen are stored in the settings, so a newer version found earlier is shown again on the next start without a request. Started after the main window is shown, never blocks start-up or quit; a request in flight at quit is aborted.
5. **Silent failure.** Offline, timeout, HTTP error, the rate limit or an invalid answer change nothing visible; they are logged at info level only.
6. **UI.** When a newer version is known, the permanent status-bar entry next to the version reads "Version X.Y.Z available", is keyboard-accessible and opens the URL above on a click. No dialog, no automatic download or installation.

## Konsequenzen

Positive:

- Users learn about new releases without leaving the app; the check is cheap (one small request a day at most) and can be switched off.
- The parsing and comparison are pure functions and fully testable without a network.

Negative:

- TriMark now contacts a third party (GitHub) by default; README and arc42 have to say so, and the preference has to be easy to find.
- On Linux the check depends on the system's OpenSSL being loadable by Qt from the AppImage; if it is not, the check fails silently.
- The repository URL is compiled in; moving the repository needs a release with the new URL.

Constitution rules: no rule text changes. Architecture rule 4 (network off the GUI thread) is met by the asynchronous API; Security rule 3 (no credentials) is met because the request is unauthenticated; no new dependency (Qt Network is already part of the stack, ADR 0005).

---
feature: open-with
status: draft
archive-after:
---

# Plan — Open Markdown files with TriMark from the file manager (`open-with`)

Reihenfolge der Umsetzung. Jede Task nennt das Akzeptanzkriterium, auf das sie einzahlt.

One issue, one branch `feat/open-with`, one pull request together with ADR 0005 (to be accepted by the owner before the merge). Code and tests by the architect, issue and PR plus read-only review by OpenCode, README and arc42 by agy. The PR passes `ctest` and `sdd gate pre-merge`.

- [ ] AC-1, AC-5 `app/OpenRequest`: argument parsing, message encode/decode with limits; `tst_openrequest`.
- [ ] AC-3, AC-5 `app/SingleInstance`: forward, listen with stale-socket retry, per-connection buffer and timeout; `Qt6::Network` in CMake; `tst_singleinstance`.
- [ ] AC-1, AC-4, AC-5 `MainWindow::openExternalFiles`, `canOpenExternally` (shared with drop), `bringToFront`; `tst_mainwindow`.
- [ ] AC-2, AC-3 `Application::openFiles`, `QFileOpenEvent` filter, `main.cpp` wiring; `tst_mainwindow`.
- [ ] AC-6 `resources/macos/Info.plist.in`, `MACOSX_BUNDLE_INFO_PLIST`, `trimark.desktop`; `tests/tools/test_open_with_registration.sh`; manual check on macOS (Finder "Open with", running and not running) shown in the PR.
- [ ] AC-7 German and English translations.
- [ ] AC-8 README, arc42 (agy), CHANGELOG.

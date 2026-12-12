---
feature: windows-installer
status: archived
archive-after:
release: 0.5.0
---

# Plan — Packaging layout and the Windows installer (`windows-installer`)

Reihenfolge der Umsetzung. Jede Task nennt das Akzeptanzkriterium, auf das sie einzahlt.

One issue, one branch `feat/windows-installer` (after PR #56 is merged, because it moves `trimark.desktop` and the open-with test script), one pull request with ADR 0006 (accepted by the owner on 2026-12-12). Code and tests by the architect, issue and PR plus read-only review by OpenCode, README and arc42 by agy. The PR passes `ctest` and `sdd gate pre-merge`; the installer itself is built and tried on Windows by the owner.

- [x] AC-1 Move the scripts and the desktop entry with `git mv`, root detection, update every reference; `tests/tools/test_packaging_layout.sh`.
- [x] AC-2, AC-3, AC-4 `packaging/windows/trimark.iss.in` from the owner's script; `configure_file`; `tests/tools/test_windows_installer_script.sh` on the generated script.
- [x] AC-5 `packaging/windows/CMakeLists.txt` with the `windows-installer` target (Windows only).
- [x] AC-6 README, arc42 (agy), CHANGELOG.
- [x] AC-3, AC-4, AC-5 Owner on Windows: build the installer, install per user, Explorer "Open with" lists TriMark for `.md`, uninstall removes the entries. (owner, 2026-12-12: installer build with CMake and installation on Windows OK)

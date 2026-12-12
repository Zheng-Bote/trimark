---
feature: app-icon
status: archived
archive-after:
release: 0.4.0
---

# Plan — Application icon (`app-icon`)

Reihenfolge der Umsetzung. Jede Task nennt das Akzeptanzkriterium, auf das sie einzahlt.

One issue, one branch `feat/app-icon`, one pull request. The PR builds with `-DTRIMARK_WARNINGS_AS_ERRORS=ON`, passes `ctest` and `sdd gate pre-merge`, updates CHANGELOG, README and arc42, and is reviewed before the human merges.

- [x] AC-1 SVG master with SPDX header, `tools/render-app-icon.sh`, generated files committed; tests.
- [x] AC-2 macOS bundle icon in CMake; verification.
- [x] AC-3 Windows `.ico` and `.rc`; test of the ICO sizes.
- [x] AC-4 `IconProvider::applicationIcon()`, `QApplication::setWindowIcon` at start-up; tests. CHANGELOG, README (one sentence, script mention in the build section), arc42 (feature-table row, `IconProvider` row, deployment note on the bundle icon).

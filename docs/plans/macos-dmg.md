---
feature: macos-dmg
status: active
archive-after:
---

# Plan — Release DMG for macOS (`macos-dmg`)

Reihenfolge der Umsetzung. Jede Task nennt das Akzeptanzkriterium, auf das sie einzahlt.

One issue, one branch `feat/macos-dmg`, one pull request together with ADR 0004 (status `proposed`; the owner accepts it before the merge). The PR passes `ctest` and `sdd gate pre-merge` and is reviewed before the human merges.

- [x] AC-1 Script skeleton: options, checks, `--help`, `--dry-run`; test script registered in ctest on APPLE.
- [x] AC-2 Build, staging, `macdeployqt`, self-containment check (as a testable function).
- [x] AC-3 Ad-hoc and Developer ID signing, verification, optional notarization.
- [x] AC-4 DMG layout, naming, `hdiutil verify`, checksum, `.gitignore`; real run on macOS for the PR's Verification.
- [x] AC-5 README (build and open the DMG), arc42 (deployment view, risk list, ADR 0004 in the decisions list), CHANGELOG.

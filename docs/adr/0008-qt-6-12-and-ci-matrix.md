---
status: proposed
date: 2026-12-25
supersedes: []
references: [docs/adr/0002-tech-stack.md, constitution.md, CMakeLists.txt, .github/workflows/build.yml]
---

# ADR 0008 — Qt 6.12 as the minimum version and a build and test matrix in CI

## Kontext

ADR 0002 sets Qt 6.10 as the minimum, but TriMark is developed and released with Qt 6.12 only, and nothing checks the older version. Two test suites already use the `QDragEnterEvent(QPointF, …)` constructor, which does not compile with Qt 6.10. The owner has Qt 6.12 installed on macOS, Windows and Linux and proposed it as the minimum on 2026-12-25.

ADR 0002 also asks for warnings as errors in CI, but GitHub Actions runs only the `sdd` gate. A first matrix (PR #16, 2026-12-10) was closed unmerged: it had to use Qt 6.10.3, because the Qt installer action did not find Qt WebEngine for 6.12, and then failed on the two test suites above. Qt does publish the WebEngine 6.12.1 binaries in its public online repository, in a directory layout that the released `aqtinstall` 3.3.0 cannot read. The development version of `aqtinstall` can: a dry run on 2026-12-25 resolved Qt 6.12.1 with WebEngine for Linux, macOS and Windows.

## Entscheidung

1. **Minimum version.** Qt 6.12 or newer on every platform. This replaces "Qt 6.10 or newer" in decision 1 of ADR 0002; the rest of ADR 0002 stays in force. CMake enforces the minimum.
2. **CI matrix.** `.github/workflows/build.yml` configures, builds and tests TriMark on Linux (GCC), macOS (Apple Clang) and Windows (MSVC 2022) for every pull request and every push to `main`, with `TRIMARK_WARNINGS_AS_ERRORS=ON`.
3. **Qt in CI.** Qt 6.12.1 comes from Qt's public online repository through `jurplel/install-qt-action`, without a Qt account. `aqtinstall` is installed from a pinned commit until a release supports this layout; then the pin is replaced by that release. Actions are pinned to a commit SHA.
4. **Scope.** The matrix checks; it does not package, sign or publish. It needs no secrets and only read access to the repository.

## Konsequenzen

Positive:

- The declared minimum is the version that is developed, tested and shipped.
- Compiler warnings and regressions on all three platforms show up in the pull request.

Negative:

- Building with a distribution's Qt older than 6.12 is no longer possible; those users need the Qt online installer.
- CI depends on an unreleased `aqtinstall` commit and on the layout of Qt's repository; a change there can break the matrix without a change in TriMark.
- Every pull request waits for three builds with Qt WebEngine.

Constitution rules: no rule text changes. Strict rule 1 (no warnings on GCC, Apple Clang and MSVC) is now checked automatically; Clang on Linux is not part of the matrix. `aqtinstall` and the actions are CI tools and not dependencies of the application.

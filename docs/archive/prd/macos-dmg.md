---
feature: macos-dmg
status: archived
archive-after:
touches:
  - tools/**
  - tests/**
  - .gitignore
  - sdd.config.yaml
  - README.md
  - CHANGELOG.md
  - docs/arc42.md
  - docs/architecture/**
release: 0.4.0
---

# PRD — Release DMG for macOS (`macos-dmg`)

## Problem

TriMark can only be used by building it from source. To let others test and use it on a Mac, the owner needs a release disk image that runs without a Qt installation. Requested by the owner on 2026-12-11.

## Ziel

One script builds a self-contained, signed release `.dmg` of TriMark for macOS from the current checkout (ADR 0004).

## Nutzer

- The owner and future maintainers who publish TriMark releases on macOS.
- Testers and users who install TriMark from the DMG.

## Umfang

- `tools/package-macos-dmg.sh`: release build, `macdeployqt`, signing, DMG, checksum, optional notarization.
- Documentation of the release steps.

## Nicht-Ziele

- Linux and Windows packages, an installer (`.pkg`), a universal (arm64 + x86_64) binary, automatic updates.
- Building the DMG in CI or uploading it to GitHub Releases.
- Buying or storing signing certificates.

## Akzeptanzkriterien

- **AC-1** `tools/package-macos-dmg.sh` builds TriMark in Release from the current checkout (tests off) into its own build directory and refuses to run on a platform other than macOS or when a required tool is missing, naming the tool. `--help` describes every option; `--dry-run` prints each step without changing anything.
- **AC-2** The resulting `TriMark.app` is self-contained: it contains the Qt frameworks, plug-ins and the Qt WebEngine helper, and no Mach-O file in it refers to the Qt installation or another path outside the bundle and the system.
- **AC-3** The bundle is signed: ad-hoc by default; with `--sign "<Developer ID Application: …>"` with hardened runtime and secure timestamp. `codesign --verify --deep --strict` passes either way. With `--notarize <keychain-profile>` (requires a Developer ID) the DMG is notarized and stapled; credentials never appear in the repository or in the script's output.
- **AC-4** The script writes `dist/TriMark-<version>-macos-<arch>.dmg` (version from the build, architecture of the build machine) containing `TriMark.app`, a link to `/Applications`, `LICENSE` and `THIRD_PARTY_NOTICES.md`, plus a `.sha256` file; `hdiutil verify` passes. `dist/` is ignored by git.
- **AC-5** README explains how to build the DMG and how to open an ad-hoc signed TriMark on another Mac; arc42 records the packaging (deployment view, risk list, ADR 0004).

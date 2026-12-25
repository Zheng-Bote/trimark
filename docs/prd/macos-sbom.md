---
feature: macos-sbom
status: active
archive-after:
touches:
  - packaging/sbom/**
  - sdd.config.yaml
  - packaging/macos/package-macos-dmg.sh
  - tests/CMakeLists.txt
  - tests/tools/**
  - README.md
  - docs/arc42.md
  - CHANGELOG.md
---

# PRD — Software bill of materials for the macOS disk image (`macos-sbom`)

## Problem

A release should say which components it contains. The file made with Trivy for 0.5.0 lists no component at all, because Trivy recognises neither the Qt frameworks nor cmark-gfm. Nobody noticed. The file for 0.6.0 was made by hand with a throw-away script.

## Ziel

Every macOS disk image comes with a complete software bill of materials, made in the same run.

## Nutzer

The maintainer who publishes a release, and users who check components, licences and known vulnerabilities.

## Umfang

- The packager writes an SPDX 2.3 file in JSON next to the disk image.
- It lists TriMark, its third-party components, the bundled Qt libraries and plug-ins, the third-party code inside them and the Chromium components of Qt WebEngine.

## Nicht-Ziele

- The Windows installer and the Linux AppImage (a later step).
- Uploading files to a GitHub release.
- Looking up known vulnerabilities.
- Components of macOS itself and build tools.

## Akzeptanzkriterien

- **AC-1** The packager writes `TriMark-<version>-macos-<arch>.spdx.json` next to the disk image. It names the version of the bundle and the SHA-256 of the disk image. `--dry-run` prints the step, `--no-sbom` skips it.
- **AC-2** The file lists every bundled Qt library and plug-in with the licence that Qt states, the third-party code they contain, and the Chromium components when Qt WebEngine is bundled. Qt modules that are not in the bundle, build tools and system libraries are not listed.
- **AC-3** Every component of `THIRD_PARTY_NOTICES.md` is listed with version, source and licence, without a second list to maintain.
- **AC-4** When a bundled binary has no entry in Qt's own bills of materials, when these are missing, or when a notice is incomplete, the run fails, names the cause and leaves no bill of materials behind.

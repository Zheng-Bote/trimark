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

# Tech Spec — Software bill of materials for the macOS disk image (`macos-sbom`)

## Kontext

PRD `docs/prd/macos-sbom.md`, packager from ADR 0004. The Qt installer puts an SPDX 2.3 document per Qt repository into `<prefix>/sbom/*.spdx.json`. They name each library file, its licence, its dependencies and bundled third-party code; one more document lists the Chromium components of Qt WebEngine.

## Architektur

`packaging/sbom/generate_sbom.py` uses the Python standard library only and works with Python 3.9, which the Xcode Command Line Tools contain. It is a release tool like the packager and no dependency of TriMark, so it needs no ADR.

1. Walk the bundle and collect every Mach-O file. The main program named in `Info.plist` is TriMark itself.
2. Find the Qt package that contains a file of the same name. No match is an error.
3. Follow `DEPENDS_ON` from there, across documents. Stop at system libraries, at Qt modules with a shared library that is not bundled, and at modules that only hold build settings. Static libraries are followed, because their code is inside the bundled library.
4. Add all packages of the Chromium document when `WebEngineCore` is bundled.
5. Add one package per section of `THIRD_PARTY_NOTICES.md`, except Qt.
6. Write the document to a temporary file and rename it.

The packager calls it last, after stapling, because the document contains the hash of the finished disk image. Before the build it checks that Qt's documents exist, and it removes an old file of the same name.

## Schnittstellen

```sh
generate_sbom.py --app <TriMark.app> --artifact <dmg> --qt <prefix> \
    --notices <THIRD_PARTY_NOTICES.md> --output <file.spdx.json>
package-macos-dmg.sh [--no-sbom]
```

`--no-sbom` is for Qt installations without these documents.

## Datenmodell

SPDX 2.3 JSON. The namespace is derived from the hash of the disk image. `SOURCE_DATE_EPOCH` sets the creation time when it is given. Packages are copied from Qt without file lists, so `filesAnalyzed` is false.

## Umsetzung der Akzeptanzkriterien

| AC | Test |
|---|---|
| AC-1 | `test_generate_sbom.py` (name, version, hash), `test_package_macos_dmg.sh` (dry run, `--no-sbom`) |
| AC-2, AC-3, AC-4 | `test_generate_sbom.py` with a small made-up bundle and Qt documents |

The run with a real bundle and the check with the official SPDX validator are shown in the pull request.

## Sicherheit

The script reads local files only and opens no network connection. The document contains no local paths.

## Offene Punkte

- Windows and Linux need another way to find the bundled binaries; the rest can be shared.

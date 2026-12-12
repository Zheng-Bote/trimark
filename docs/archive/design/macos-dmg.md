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

# Tech Spec — Release DMG for macOS (`macos-dmg`)

## Kontext

PRD: `docs/prd/macos-dmg.md`; decision: ADR 0004. Existing: `MACOSX_BUNDLE`, bundle icon (`app-icon`), `PROJECT_VERSION` in `CMakeLists.txt`, `resources/licenses/THIRD_PARTY_NOTICES.md`, `LICENSE`.

## Architektur

**Script `tools/package-macos-dmg.sh`** (bash, `set -euo pipefail`, SPDX header, style of `tools/render-app-icon.sh`). Options:
- `--qt <prefix>` Qt installation (default: `$QT_PREFIX`, else `$HOME/Qt/6.12.1/macos` if it exists); `macdeployqt` is taken from `<prefix>/bin`.
- `--build-dir <dir>` (default `build-release-macos`), `--output <dir>` (default `dist`), `--skip-build` (reuse an existing build dir).
- `--sign <identity>` (default `-`, ad-hoc), `--notarize <keychain-profile>` (only with a non-ad-hoc identity, else error).
- `--dry-run`, `--help`.

Steps:
1. Checks: `uname -s` is `Darwin`; tools present (`cmake`, `macdeployqt`, `codesign`, `hdiutil`, `shasum`, `otool`, and `xcrun notarytool`/`stapler` only when notarizing); a missing tool stops with its name.
2. Build: `cmake -S . -B <build-dir> -DCMAKE_PREFIX_PATH=<qt> -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF` and `cmake --build <build-dir> -j`.
3. Stage: copy `<build-dir>/src/TriMark.app` into a fresh temporary staging folder (`mktemp -d`, removed by a `trap`), never modifying the build tree's bundle.
4. Deploy: `macdeployqt <staged>/TriMark.app -always-overwrite` (no `-dmg`; no `-codesign`, signing is step 6).
5. Check self-containment: for every Mach-O file in the bundle (`file` reports Mach-O), `otool -L` must list only `@rpath`, `@executable_path`, `@loader_path`, `/usr/lib/` and `/System/` entries; anything else (e.g. the Qt prefix, `/opt/homebrew`) fails the script with the offending file and reference.
6. Sign: ad-hoc → `codesign --force --deep --sign - <app>`; identity → sign nested code inside-out (frameworks, helpers incl. `QtWebEngineProcess.app`, then the app) with `--options runtime --timestamp`, using the entitlements file `tools/macos/TriMark.entitlements` only if Qt WebEngine's JIT requires it under the hardened runtime (`com.apple.security.cs.allow-jit`; add the file only if the notarized app fails without it, and say so in the PR). Then `codesign --verify --deep --strict --verbose=2`.
7. Version and architecture: `CFBundleShortVersionString` from the staged `Info.plist` (`/usr/libexec/PlistBuddy`), architecture from `lipo -archs` of the main executable (`arm64`, `x86_64`, or `universal` if both).
8. DMG: a second staging folder with the app, `ln -s /Applications Applications`, `LICENSE`, `THIRD_PARTY_NOTICES.md`; `hdiutil create -volname "TriMark <version>" -srcfolder … -fs HFS+ -format UDZO -ov <output>/TriMark-<version>-macos-<arch>.dmg`; with an identity also `codesign --sign <identity> --timestamp` on the DMG; `hdiutil verify`.
9. Notarize (optional): `xcrun notarytool submit <dmg> --keychain-profile <profile> --wait`, then `xcrun stapler staple <dmg>`; the script never echoes credentials.
10. Checksum: `shasum -a 256 <dmg> > <dmg>.sha256` (file name only, so `shasum -c` works in `dist/`); print the path, size and checksum.

**`--dry-run`** prints every command with its arguments instead of running it (the checks of step 1 still run) and creates nothing.

**`.gitignore`**: `dist/` and `build-release-macos/`.

## Schnittstellen

- `tools/package-macos-dmg.sh [options]`; exit code 0 on success, non-zero with a message on any failure.

## Datenmodell

None.

## Umsetzung der Akzeptanzkriterien

- **AC-1** — `tests/tools/test_package_macos_dmg.sh` (bash, registered with `add_test` only on APPLE): `--help` exits 0 and names every option; `--dry-run` exits 0, prints the cmake, macdeployqt, codesign and hdiutil steps and creates neither `dist/` nor the build dir; an unknown option and `--notarize` with ad-hoc signing exit non-zero; a missing tool (via a `PATH` without it) exits non-zero naming it. Each test function carries `# macos-dmg AC-<n>: …` directly above it.
- **AC-2, AC-3, AC-4** — the expensive real run is not part of ctest. The PR's Verification shows a real run on the owner's Mac with ad-hoc signing: the script's output, `codesign --verify --deep --strict`, the self-containment check result, `hdiutil verify`, `hdiutil attach` + `ls` of the volume, `shasum -c`, the DMG size, and a smoke start of the app from the mounted DMG (`open`, process seen, quit). The test script additionally covers the self-containment checker as a function on a fake bundle with one bad reference (fails) and one clean (passes), if the checker is factored into a function (preferred).
- **AC-5** — review of README and arc42.

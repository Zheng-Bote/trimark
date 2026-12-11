---
status: accepted
date: 2026-12-11
supersedes: []
references: [docs/adr/0002-tech-stack.md, docs/prd/macos-dmg.md, docs/design/macos-dmg.md, constitution.md]
---

# ADR 0004 — macOS release packaging as a DMG built with macdeployqt

## Kontext

Up to 0.2.0 TriMark has no packaging: users build from source (arc42, risk "No packaging yet"). The owner asked on 2026-12-11 for a script that builds a release `.dmg` for macOS, to hand TriMark to testers and users. Qt WebEngine makes a self-contained bundle non-trivial: the app needs the Qt frameworks, `QtWebEngineProcess.app`, the WebEngine resources and translations inside the bundle. Gatekeeper on current macOS blocks unsigned downloaded apps and warns about apps that are not notarized.

## Entscheidung

1. macOS releases are distributed as a compressed read-only disk image (`hdiutil`, `UDZO`) named `TriMark-<version>-macos-<arch>.dmg`, containing `TriMark.app`, a link to `/Applications`, `LICENSE` and `THIRD_PARTY_NOTICES.md`, plus a `.sha256` file next to it.
2. The bundle is made self-contained with Qt's own `macdeployqt` from the Qt installation used for the build (handles the frameworks, plug-ins and the Qt WebEngine helper). No third-party packaging tool is added.
3. Signing: ad-hoc (`codesign -s -`) by default, so the bundle is consistent and runs locally; with a Developer ID identity the script signs with the hardened runtime and a secure timestamp, and with a `notarytool` keychain profile it notarizes and staples the DMG. Credentials are never stored in the repository; they are passed as arguments or come from the keychain.
4. The script `tools/package-macos-dmg.sh` is a developer and release tool only; it adds no build-time or run-time dependency to TriMark. It uses only tools that ship with Xcode Command Line Tools and Qt (`cmake`, `macdeployqt`, `codesign`, `hdiutil`, `xcrun notarytool`/`stapler`, `shasum`).

## Konsequenzen

Positive:

- One reproducible command produces a DMG that runs on a Mac without a Qt installation.
- No new dependency; the signing level can grow from ad-hoc to Developer ID + notarization without changing the script's structure.

Negative:

- An ad-hoc signed DMG is not trusted by Gatekeeper on other Macs: users must open it via right click → Open (or remove the quarantine attribute) until a Developer ID and notarization are used.
- The DMG is large (Qt WebEngine, about 150–250 MB uncompressed) and built for the architecture of the build machine only (no universal binary).
- Linux and Windows packaging remain open.

Constitution rules: no rule text changes; the arc42 risk "No packaging yet" is narrowed to Linux and Windows.

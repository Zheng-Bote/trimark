---
feature: windows-installer
status: archived
archive-after:
touches:
  - packaging/**
  - tools/**
  - build_appimage.sh
  - trimark.desktop
  - CMakeLists.txt
  - src/CMakeLists.txt
  - tests/**
  - sdd.config.yaml
  - .gitignore
  - README.md
  - CHANGELOG.md
  - docs/arc42.md
  - docs/architecture/**
release: 0.5.0
---

# Tech Spec — Packaging layout and the Windows installer (`windows-installer`)

## Kontext

PRD: `docs/prd/windows-installer.md`; decision: ADR 0006 (accepted), building on ADR 0004 (DMG) and ADR 0005 (decision 4, Windows registration). Input: the owner's `win_innosetup.iss` (Inno Setup wizard output, `AppId={AE85B325-792A-42DB-A0B8-EDF06262A1B1}`, `PrivilegesRequired=lowest` with dialog override, English/German, optional desktop icon, launch after install). The Windows build is multi-config (Visual Studio generator); `TriMark.exe` lands in `build\src\Release\`. `install(TARGETS TriMark RUNTIME DESTINATION bin)` exists.

## Architektur

**Moves (`git mv`, history kept):** `build_appimage.sh` → `packaging/linux/build_appimage.sh`, `trimark.desktop` → `packaging/linux/trimark.desktop`, `tools/package-macos-dmg.sh` → `packaging/macos/package-macos-dmg.sh`. Both scripts derive the repository root from their own location (`$(cd "$(dirname "$0")/../.." && pwd)`) instead of assuming the working directory. All references are updated: `tests/CMakeLists.txt`, `tests/tools/*.sh` (`tests/tools/` keeps its name: it tests scripts of every kind), README, arc42, `docs/architecture/*`, `.gitignore` comments, `sdd.config.yaml` if it names a path.

**Template `packaging/windows/trimark.iss.in`** (SPDX header as an Inno comment; needs Inno Setup 6.3 or later because of `x64compatible`), placeholders filled by CMake `configure_file(... @ONLY NEWLINE_STYLE CRLF)`. `configure_file` replaces an unknown placeholder with nothing, so the test checks every placeholder of the template against the known list and every `#define` for a non-empty value.
- `#define` block: `AppName "@TRIMARK_INSTALLER_APP_NAME@"`, `ProgName "@PROJECT_NAME@"`, `AppVersion "@PROJECT_VERSION@"`, `AppPublisher "@TRIMARK_INSTALLER_PUBLISHER@"`, `AppURL "@TRIMARK_INSTALLER_URL@"`, `AppExeName "@PROJECT_NAME@.exe"`, `ProgId "TriMark.Markdown"`, `StageDir "@TRIMARK_INSTALLER_STAGE_DIR_NATIVE@"`, `SourceDir "@TRIMARK_INSTALLER_SOURCE_DIR_NATIVE@"`, `OutputDir "@TRIMARK_INSTALLER_OUTPUT_DIR_NATIVE@"`. Paths are converted with `cmake_path(NATIVE_PATH … NORMALIZE)`, without a trailing separator.
- `[Setup]`: the owner's `AppId`, `AppName`, `AppVersion`, `AppVerName={#AppName} {#AppVersion}`, publisher and URLs (support: `/issues`, updates: `/releases`), `VersionInfoVersion={#AppVersion}`, `DefaultDirName={autopf}\TriMark`, `DisableProgramGroupPage=yes`, `ArchitecturesAllowed=x64compatible`, `ArchitecturesInstallIn64BitMode=x64compatible`, `PrivilegesRequired=lowest`, `PrivilegesRequiredOverridesAllowed=dialog`, `LicenseFile={#SourceDir}\LICENSE`, `SetupIconFile={#SourceDir}\resources\app-icon\trimark.ico`, `UninstallDisplayIcon={app}\TriMark.exe`, `OutputDir={#OutputDir}`, `OutputBaseFilename={#ProgName}-{#AppVersion}-windows-x64-setup`, `Compression=lzma2`, `SolidCompression=yes`, `WizardStyle=modern`, `ChangesAssociations=yes`.
- `[Languages]`: English, German (as before).
- `[Tasks]`: `desktopicon`, unchecked (as before).
- `[Files]`: `{#StageDir}\*` recursive into `{app}`; `{#SourceDir}\LICENSE` and `{#SourceDir}\resources\licenses\THIRD_PARTY_NOTICES.md` into `{app}`.
- `[Icons]`: Start menu and optional desktop shortcut to `{app}\TriMark.exe` (the executable carries the icon via `trimark.rc`).
- `[Registry]` (root `HKA`, i.e. HKCU per user, HKLM for an administrative install):
  - `Software\Classes\TriMark.Markdown`: `(Default)` = "Markdown document", flags `uninsdeletekey`; `…\DefaultIcon` = `{app}\TriMark.exe,0`; `…\shell\open\command` = `"{app}\TriMark.exe" "%1"`.
  - For each of `.md`, `.markdown`, `.mdown`: `Software\Classes\<ext>\OpenWithProgids`, value `TriMark.Markdown` of type `REG_NONE` (`ValueType: none`), flags `uninsdeletevalue`. The `(Default)` value of `<ext>` is never written.
  - `Software\Classes\Applications\TriMark.exe`: `FriendlyAppName` = `{#AppName}`, flags `uninsdeletekey`; `…\SupportedTypes` values `.md`, `.markdown`, `.mdown` (`REG_NONE`); `…\shell\open\command` = `"{app}\TriMark.exe" "%1"`.
- `[Run]`: launch after install (as before).

**CMake (`packaging/windows/CMakeLists.txt`, added unconditionally by the top level after `include(CPack)`):**
- Cache: `TRIMARK_INSTALLER_APP_NAME` ("TriMark Markdown Viewer and Editor"), `TRIMARK_INSTALLER_PUBLISHER` (`PROG_ORGANIZATION_NAME`), `TRIMARK_INSTALLER_URL` (`PROJECT_HOMEPAGE_URL`).
- Stage `<build>/installer-stage`, output `<build>/dist`; `configure_file(trimark.iss.in <build>/packaging/trimark.iss)` on every platform, so the tests can check the result; then `return()` unless `WIN32`.
- Windows only: `TRIMARK_ISCC` (`find_program(NAMES ISCC iscc PATHS` the three usual Inno Setup 6 folders`)`), windeployqt from `Qt6::windeployqt` or `find_program(TRIMARK_WINDEPLOYQT …)` in the Qt prefix; `add_custom_target(windows-installer … DEPENDS TriMark VERBATIM)` runs `cmake -P packaging/windows/BuildInstaller.cmake` with the configuration (`$<CONFIG>`), the folders, the executable path, windeployqt, ISCC and the script.
- `BuildInstaller.cmake`: stops with a message for a configuration other than Release, a missing windeployqt or a missing ISCC.exe (naming the generated script); then removes the stage, `cmake --install <build> --config Release --prefix <stage>` (the install rule puts `TriMark.exe` into `<stage>/bin`, so `StageDir` is `<stage>\bin`), checks the executable, runs `windeployqt --release`, creates the output folder and runs `ISCC /Q <script>`; every failing step stops the target.

## Schnittstellen

- `cmake --build <build> --config Release --target windows-installer` (Windows).
- `packaging/linux/build_appimage.sh`, `packaging/macos/package-macos-dmg.sh [options]` (unchanged options).
- Generated `<build>/packaging/trimark.iss` for running `ISCC` by hand.

## Datenmodell

Registry keys under `HKA\Software\Classes` as listed above; nothing else is written.

## Umsetzung der Akzeptanzkriterien

| AC | Implementation | Test |
|---|---|---|
| AC-1 | `git mv`, root detection in the scripts, reference updates | `tests/tools/test_packaging_layout.sh` (old paths absent, new files present and executable, no reference to the old paths outside archive/ADR/CHANGELOG); `test_package_macos_dmg.sh` and `test_open_with_registration.sh` run against the new paths; the DMG script's `--dry-run` from another working directory |
| AC-2 | template + `configure_file` | `test_windows_installer_script.sh` on the generated `<build>/packaging/trimark.iss` (CTest passes its path on every platform): version equals `PROJECT_VERSION`, `AppId` kept, no `@…@` left, no drive-letter path in the template, `LicenseFile`/`SetupIconFile` point into the source tree |
| AC-3 | `[Setup]`, `[Languages]`, `[Tasks]`, `[Files]`, `[Icons]` | same script: `OutputBaseFilename`, `PrivilegesRequired=lowest` + dialog override, both languages, desktop task unchecked, LICENSE and notices in `[Files]`; the real installer run is shown in the PR by the owner (Windows) |
| AC-4 | `[Registry]` | same script: the three `OpenWithProgids` values with `uninsdeletevalue`, ProgID with command `"{app}\TriMark.exe" "%1"`, `SupportedTypes`, `ChangesAssociations=yes`, and no `Subkey: "Software\Classes\.md"` line with an empty `ValueName` (= default); manual Windows check by the owner (Explorer "Open with" lists TriMark; uninstall removes it) |
| AC-5 | `packaging/windows/CMakeLists.txt`, `BuildInstaller.cmake` | `test_windows_installer_script.sh::test_installer_target` (static: Windows-only target wired to the step script, the three checks, the order install → windeployqt → ISCC, `dist/` ignored); running it is manual by the owner on Windows |
| AC-6 | README, arc42, CHANGELOG | `test_packaging_layout.sh` (README names the three package commands with the new paths; arc42 lists ADR 0006) |

Each shell test function carries `# windows-installer AC-<n>: …` directly above it. Both shell tests run where bash runs (macOS, Linux, CI), not on Windows: the script consumed on Windows is checked on the other platforms, and the installer itself is tried by the owner.

## Sicherheit

The installer writes only under `Software\Classes` of the chosen hive, never a default association, and removes its keys on uninstall. No credentials or certificates are involved. The command line passes the path quoted (`"%1"`); TriMark treats it as untrusted input (ADR 0005).

## Offene Punkte

- Code signing of `TriMark.exe` and the installer: not planned (owner's decision for macOS applies likewise until stated otherwise).

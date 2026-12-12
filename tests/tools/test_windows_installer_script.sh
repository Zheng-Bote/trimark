#!/usr/bin/env bash
# SPDX-License-Identifier: Apache-2.0
#
# @file tests/tools/test_windows_installer_script.sh
# @brief Tests of the Inno Setup script of the Windows installer (feature
#        windows-installer, ADR 0006).
#
# Usage: test_windows_installer_script.sh <generated trimark.iss> <project version>
# CTest passes <build>/packaging/trimark.iss, which CMake writes on every
# platform. The installer itself is built and tried on Windows only.
set -uo pipefail

harness_dir=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
readonly harness_dir
readonly repo_root="${harness_dir}/../.."
readonly template="${repo_root}/packaging/windows/trimark.iss.in"
readonly script="${1:-}"
readonly version="${2:-}"

failures=0

run_test()
{
    local name=$1
    if "${name}"; then
        printf 'PASS %s\n' "${name}"
    else
        printf 'FAIL %s\n' "${name}" >&2
        failures=$((failures + 1))
    fi
}

# Fails with a message unless the generated script contains the exact line.
expect_line()
{
    if ! tr -d '\r' < "${script}" | grep -qxF -- "$1"; then
        printf 'missing line: %s\n' "$1" >&2
        return 1
    fi
}

# windows-installer AC-2: the template names no machine path and no version.
test_template_is_generic()
{
    if grep -nE '[A-Za-z]:\\|/Users/|/home/|[0-9]+\.[0-9]+\.[0-9]+' "${template}"; then
        printf 'the template names a machine path or a fixed version\n' >&2
        return 1
    fi
}

# windows-installer AC-2: CMake filled every value; the version is the
# project's, the AppId is kept, license and icon come from the source tree.
test_generated_values()
{
    [[ -f "${script}" ]] || { printf 'no generated script: %s\n' "${script}" >&2; return 1; }
    if grep -n '@[A-Z_]*@' "${script}"; then
        printf 'unfilled placeholders\n' >&2
        return 1
    fi
    expect_line "#define AppVersion \"${version}\"" &&
    expect_line '#define AppName "TriMark Markdown Viewer and Editor"' &&
    expect_line 'AppId={{AE85B325-792A-42DB-A0B8-EDF06262A1B1}' &&
    expect_line 'LicenseFile={#SourceDir}\LICENSE' &&
    expect_line 'SetupIconFile={#SourceDir}\resources\app-icon\trimark.ico' &&
    [[ -f "${repo_root}/LICENSE" && -f "${repo_root}/resources/app-icon/trimark.ico" ]]
}

# windows-installer AC-3: file name, per-user default, languages, shortcuts,
# licence files.
test_installer_setup()
{
    expect_line 'OutputBaseFilename={#ProgName}-{#AppVersion}-windows-x64-setup' &&
    expect_line '#define ProgName "TriMark"' &&
    expect_line 'PrivilegesRequired=lowest' &&
    expect_line 'PrivilegesRequiredOverridesAllowed=dialog' &&
    expect_line 'Name: "english"; MessagesFile: "compiler:Default.isl"' &&
    expect_line 'Name: "german"; MessagesFile: "compiler:Languages\German.isl"' &&
    expect_line 'Name: "desktopicon"; Description: "{cm:CreateDesktopIcon}"; GroupDescription: "{cm:AdditionalIcons}"; Flags: unchecked' &&
    expect_line 'Name: "{autoprograms}\{#AppName}"; Filename: "{app}\{#AppExeName}"' &&
    expect_line 'Source: "{#SourceDir}\LICENSE"; DestDir: "{app}"; Flags: ignoreversion' &&
    expect_line 'Source: "{#SourceDir}\resources\licenses\THIRD_PARTY_NOTICES.md"; DestDir: "{app}"; Flags: ignoreversion'
}

# windows-installer AC-4: "Open with" only, removed on uninstall, never a default.
test_open_with_registry()
{
    local extension
    expect_line 'ChangesAssociations=yes' &&
    expect_line '#define ProgId "TriMark.Markdown"' &&
    expect_line 'Root: HKA; Subkey: "Software\Classes\{#ProgId}"; ValueType: string; ValueName: ""; ValueData: "Markdown document"; Flags: uninsdeletekey' &&
    expect_line 'Root: HKA; Subkey: "Software\Classes\{#ProgId}\shell\open\command"; ValueType: string; ValueName: ""; ValueData: """{app}\{#AppExeName}"" ""%1"""' &&
    expect_line 'Root: HKA; Subkey: "Software\Classes\Applications\{#AppExeName}"; ValueType: string; ValueName: "FriendlyAppName"; ValueData: "{#AppName}"; Flags: uninsdeletekey' || return 1
    for extension in md markdown mdown; do
        expect_line "Root: HKA; Subkey: \"Software\\Classes\\.${extension}\\OpenWithProgids\"; ValueType: string; ValueName: \"{#ProgId}\"; ValueData: \"\"; Flags: uninsdeletevalue" || return 1
        expect_line "Root: HKA; Subkey: \"Software\\Classes\\Applications\\{#AppExeName}\\SupportedTypes\"; ValueType: string; ValueName: \".${extension}\"; ValueData: \"\"" || return 1
    done
    # The (Default) value of an extension key would make TriMark the default.
    if tr -d '\r' < "${script}" | grep -nE 'Subkey: "Software\\Classes\\\.[a-z]+"'; then
        printf 'the script writes an extension key itself\n' >&2
        return 1
    fi
    # Every registry line lives under the chosen hive only.
    if tr -d '\r' < "${script}" | grep -E '^Root:' | grep -v '^Root: HKA;'; then
        printf 'a registry line outside HKA\n' >&2
        return 1
    fi
}

# windows-installer AC-5: the target exists on Windows only and stages, deploys
# and compiles in this order; without ISCC it fails with a message naming the
# script; the output folder dist/ is ignored by git. (The target itself runs on
# Windows only; the owner builds the installer there.)
test_installer_target()
{
    local cmake_file="${repo_root}/packaging/windows/CMakeLists.txt"
    local steps
    if ! grep -q '^if(NOT WIN32)$' "${cmake_file}" ||
       ! grep -q '^add_custom_target($' "${cmake_file}" ||
       ! grep -q '^  windows-installer$' "${cmake_file}"; then
        printf 'the windows-installer target is missing or not Windows-only\n' >&2
        return 1
    fi
    steps=$(grep -nE -- '--install|--release|/Q|not found' "${cmake_file}" | cut -d: -f1 | tr '\n' ' ')
    if [[ $(wc -w <<< "${steps}") -ne 4 ]]; then
        printf 'expected install, windeployqt, ISCC and the not-found message: %s\n' "${steps}" >&2
        return 1
    fi
    if ! grep -q 'NAMES ISCC iscc' "${cmake_file}" || ! grep -q 'TRIMARK_ISCC' "${cmake_file}"; then
        printf 'ISCC.exe lookup or the TRIMARK_ISCC override is missing\n' >&2
        return 1
    fi
    if ! (cd "${repo_root}" && git check-ignore -q dist/TriMark-0.0.0-windows-x64-setup.exe); then
        printf 'dist/ is not ignored by git\n' >&2
        return 1
    fi
}

run_test test_template_is_generic
run_test test_generated_values
run_test test_installer_setup
run_test test_open_with_registry
run_test test_installer_target

printf '\n%s test(s) failed\n' "${failures}"
(( failures == 0 ))

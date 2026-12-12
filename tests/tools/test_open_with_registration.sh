#!/usr/bin/env bash
# SPDX-License-Identifier: Apache-2.0
#
# @file tests/tools/test_open_with_registration.sh
# @brief Tests of the "Open with TriMark" registrations (feature open-with).
#
# Usage: test_open_with_registration.sh [<path to TriMark.app/Contents/Info.plist>]
# Checks the Linux desktop entry and, when the Info.plist of
# the built bundle is given (CTest passes it on macOS), the macOS document type.
# Also checks that README, arc42 and CHANGELOG describe the feature.
set -uo pipefail

harness_dir=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
readonly harness_dir
readonly repo_root="${harness_dir}/../.."
readonly desktop_file="${repo_root}/packaging/linux/trimark.desktop"
readonly bundle_plist="${1:-}"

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

# Prints the value of one key of the [Desktop Entry] group.
desktop_value()
{
    awk -F= -v key="$1" '
        /^\[/ { in_entry = ($0 == "[Desktop Entry]") }
        in_entry && $1 == key { sub(/^[^=]*=/, ""); print; exit }
    ' "${desktop_file}"
}

# Prints one entry of the Info.plist given as first argument.
plist_value()
{
    /usr/libexec/PlistBuddy -c "Print :$2" "$1" 2>/dev/null
}

# open-with AC-6: the desktop entry passes file paths and declares Markdown.
test_desktop_entry()
{
    local exec mime
    exec=$(desktop_value Exec)
    mime=$(desktop_value MimeType)
    if [[ "${exec}" != "TriMark %F" ]]; then
        printf 'Exec is "%s", expected "TriMark %%F"\n' "${exec}" >&2
        return 1
    fi
    if [[ "${mime}" != "text/markdown;text/x-markdown;" ]]; then
        printf 'MimeType is "%s"\n' "${mime}" >&2
        return 1
    fi
    if command -v desktop-file-validate > /dev/null 2>&1; then
        desktop-file-validate "${desktop_file}" || return 1
    fi
}

# open-with AC-6: the bundle offers TriMark as an alternate editor for Markdown
# and keeps Qt's keys.
test_bundle_document_type()
{
    if [[ -z "${bundle_plist}" ]]; then
        printf 'skipped: no Info.plist given (not macOS)\n'
        return 0
    fi
    if [[ ! -f "${bundle_plist}" ]]; then
        printf 'missing %s\n' "${bundle_plist}" >&2
        return 1
    fi
    local entry=CFBundleDocumentTypes:0
    local uti=UTImportedTypeDeclarations:0
    [[ "$(plist_value "${bundle_plist}" "${entry}:CFBundleTypeRole")" == "Editor" ]] || return 1
    [[ "$(plist_value "${bundle_plist}" "${entry}:LSHandlerRank")" == "Alternate" ]] || return 1
    [[ "$(plist_value "${bundle_plist}" "${entry}:LSItemContentTypes:0")" \
        == "net.daringfireball.markdown" ]] || return 1
    [[ "$(plist_value "${bundle_plist}" "${uti}:UTTypeIdentifier")" \
        == "net.daringfireball.markdown" ]] || return 1
    local extensions
    extensions=$(plist_value "${bundle_plist}" \
        "${uti}:UTTypeTagSpecification:public.filename-extension")
    local extension
    for extension in md markdown mdown; do
        if ! grep -qx "[[:space:]]*${extension}" <<< "${extensions}"; then
            printf 'extension %s not declared\n' "${extension}" >&2
            return 1
        fi
    done
    # Qt's default keys must survive the own template.
    local key
    for key in CFBundleIdentifier CFBundleExecutable CFBundleShortVersionString \
        CFBundleIconFile NSPrincipalClass; do
        if [[ -z "$(plist_value "${bundle_plist}" "${key}")" ]]; then
            printf 'key %s missing\n' "${key}" >&2
            return 1
        fi
    done
}

# open-with AC-8: README, arc42 and CHANGELOG describe the feature.
test_documentation()
{
    if ! grep -qi 'open with' "${repo_root}/README.md"; then
        printf 'README does not describe "Open with"\n' >&2
        return 1
    fi
    if ! grep -q 'ADR 0005' "${repo_root}/docs/arc42.md"; then
        printf 'arc42 does not list ADR 0005\n' >&2
        return 1
    fi
    if ! grep -q 'open-with' "${repo_root}/CHANGELOG.md"; then
        printf 'CHANGELOG does not name open-with\n' >&2
        return 1
    fi
}

run_test test_desktop_entry
run_test test_bundle_document_type
run_test test_documentation

printf '\n%s test(s) failed\n' "${failures}"
(( failures == 0 ))

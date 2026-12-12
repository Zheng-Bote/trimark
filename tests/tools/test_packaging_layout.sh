#!/usr/bin/env bash
# SPDX-License-Identifier: Apache-2.0
#
# @file tests/tools/test_packaging_layout.sh
# @brief Tests of the packaging layout (feature windows-installer, ADR 0006).
#
# Usage: test_packaging_layout.sh
# Checks that the release scripts live under packaging/<platform>/, that no
# current file still names their old paths, that the scripts find the
# repository from any working directory, and that README and arc42 describe it.
set -uo pipefail

harness_dir=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
readonly harness_dir
repo_root=$(cd "${harness_dir}/../.." && pwd)
readonly repo_root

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

# windows-installer AC-1: the scripts and the desktop entry moved to packaging/.
test_files_moved()
{
    local file
    for file in packaging/linux/build_appimage.sh packaging/macos/package-macos-dmg.sh; do
        if [[ ! -x "${repo_root}/${file}" ]]; then
            printf '%s is missing or not executable\n' "${file}" >&2
            return 1
        fi
    done
    for file in packaging/linux/trimark.desktop packaging/windows/trimark.iss.in \
                packaging/windows/CMakeLists.txt packaging/windows/BuildInstaller.cmake \
                tools/render-app-icon.sh; do
        if [[ ! -f "${repo_root}/${file}" ]]; then
            printf '%s is missing\n' "${file}" >&2
            return 1
        fi
    done
    for file in build_appimage.sh trimark.desktop tools/package-macos-dmg.sh; do
        if [[ -e "${repo_root}/${file}" ]]; then
            printf '%s still exists at its old place\n' "${file}" >&2
            return 1
        fi
    done
}

# windows-installer AC-1: no current file names an old path (a bare file name
# in prose is fine, a path is not); the history in
# docs/archive, docs/adr, CHANGELOG and the feature's own documents may.
test_no_old_paths()
{
    local hits
    hits=$(cd "${repo_root}" && git grep -n -E \
        '(^|[^/[:alnum:]_.-])(tools/package-macos-dmg\.sh|\./build_appimage\.sh|\./trimark\.desktop)' \
        -- . ':!docs/archive' ':!docs/adr' ':!CHANGELOG.md' ':!*.svg' \
        ':!docs/prd/windows-installer.md' ':!docs/design/windows-installer.md' \
        ':!docs/plans/windows-installer.md' ':!tests/tools/test_packaging_layout.sh' \
        2>/dev/null || true)
    if [[ -n "${hits}" ]]; then
        printf 'old paths are still named:\n%s\n' "${hits}" >&2
        return 1
    fi
}

# windows-installer AC-1: both scripts locate the repository from their own
# place, not from the working directory.
test_scripts_find_the_repository()
{
    if ! grep -q 'REPO_ROOT="$(cd "$SCRIPT_DIR/../.." && pwd)"' \
            "${repo_root}/packaging/linux/build_appimage.sh"; then
        printf 'build_appimage.sh does not derive the repository root\n' >&2
        return 1
    fi
    if [[ "$(uname -s)" == Darwin ]]; then
        local plan
        plan=$(cd / && "${repo_root}/packaging/macos/package-macos-dmg.sh" --dry-run 2>&1) || {
            printf 'package-macos-dmg.sh --dry-run failed from /:\n%s\n' "${plan}" >&2
            return 1
        }
        if ! grep -qF "from ${repo_root}" <<< "${plan}"; then
            printf 'package-macos-dmg.sh does not build from the repository:\n%s\n' "${plan}" >&2
            return 1
        fi
    fi
}

# windows-installer AC-6: README names the three package builds with their new
# paths; arc42 lists ADR 0006; CHANGELOG names the feature.
test_documentation()
{
    local needle
    for needle in packaging/linux/build_appimage.sh packaging/macos/package-macos-dmg.sh \
                  windows-installer; do
        if ! grep -qF "${needle}" "${repo_root}/README.md"; then
            printf 'README does not mention %s\n' "${needle}" >&2
            return 1
        fi
    done
    if ! grep -q 'ADR 0006\|0006-packaging-layout' "${repo_root}/docs/arc42.md"; then
        printf 'arc42 does not list ADR 0006\n' >&2
        return 1
    fi
    if ! grep -q 'windows-installer' "${repo_root}/CHANGELOG.md"; then
        printf 'CHANGELOG does not name windows-installer\n' >&2
        return 1
    fi
}

run_test test_files_moved
run_test test_no_old_paths
run_test test_scripts_find_the_repository
run_test test_documentation

printf '\n%s test(s) failed\n' "${failures}"
(( failures == 0 ))

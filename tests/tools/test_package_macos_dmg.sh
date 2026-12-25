#!/usr/bin/env bash
# SPDX-License-Identifier: Apache-2.0
#
# @file tests/tools/test_package_macos_dmg.sh
# @brief Tests of packaging/macos/package-macos-dmg.sh (feature macos-dmg).
#
# Covers what can run without Qt and without a build: --help, --dry-run, the
# option errors, a missing tool, the self-containment check against a fake
# bundle with stubbed otool/file, the DMG name, the ignored dist/ and the
# documentation. The expensive real run (AC-2, AC-3, AC-4 on a real bundle) is
# shown in the pull request, as the Tech Spec asks.
set -uo pipefail

harness_dir=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
readonly harness_dir
readonly package_script="${harness_dir}/../../packaging/macos/package-macos-dmg.sh"
readonly docs_root="${harness_dir}/../.."

# The packaging script defines the functions under test; sourcing it does not
# run main because BASH_SOURCE and $0 differ.
# shellcheck source=../../packaging/macos/package-macos-dmg.sh
. "${package_script}"
# Sourcing sets -e; the harness checks every status itself.
set +e

work=$(mktemp -d "${TMPDIR:-/tmp}/trimark-dmg-test.XXXXXX")
readonly work
trap 'rm -rf "${work}"' EXIT

failures=0

pass()
{
    printf 'PASS %s\n' "$1"
}

fail_test()
{
    printf 'FAIL %s\n' "$1" >&2
    failures=$((failures + 1))
}

run_test()
{
    local name=$1
    if "${name}"; then
        pass "${name}"
    else
        fail_test "${name}"
    fi
}

# A Qt prefix that satisfies the macdeployqt check without a Qt installation.
make_fake_qt()
{
    local prefix=$1
    mkdir -p "${prefix}/bin"
    printf '#!/bin/sh\nexit 0\n' > "${prefix}/bin/macdeployqt"
    chmod +x "${prefix}/bin/macdeployqt"
    printf '%s\n' "${prefix}"
}

# Stub otool and file: the checker only parses their output, so a fake bundle
# needs no real Mach-O file. The bad bundle refers to /opt/homebrew.
make_stub_tools()
{
    local dir=$1
    mkdir -p "${dir}"

    cat > "${dir}/file" <<'STUB'
#!/bin/sh
printf 'Mach-O 64-bit executable arm64\n'
STUB

    cat > "${dir}/otool" <<'STUB'
#!/bin/sh
# otool -L <file>: universal binaries print one block per architecture, each
# introduced by a header line that ends with ':'.
printf '%s (architecture x86_64):\n' "$2"
printf '\t@rpath/QtCore.framework/Versions/A/QtCore (compatibility version 6.0.0, current version 6.12.1)\n'
printf '\t/usr/lib/libSystem.B.dylib (compatibility version 1.0.0, current version 1311.0.0)\n'
printf '%s (architecture arm64):\n' "$2"
printf '\t@rpath/QtCore.framework/Versions/A/QtCore (compatibility version 6.0.0, current version 6.12.1)\n'
printf '\t/System/Library/Frameworks/CoreFoundation.framework/Versions/A/CoreFoundation (compatibility version 150.0.0, current version 4040.1.255)\n'
case "$2" in
    *bad*) printf '\t/opt/homebrew/lib/libfoo.dylib (compatibility version 1.0.0, current version 1.0.0)\n' ;;
esac
STUB

    chmod +x "${dir}/file" "${dir}/otool"
}

# macos-dmg AC-1: --help exits 0 and names every option.
test_help()
{
    local output status option
    output=$(/bin/bash "${package_script}" --help 2>&1)
    status=$?
    if (( status != 0 )); then
        printf -- '--help exited %s\n' "${status}" >&2
        return 1
    fi
    for option in --qt --build-dir --output --skip-build --sign --notarize \
                  --no-sbom --dry-run --help; do
        if [[ ${output} != *"${option}"* ]]; then
            printf '%s is not described by --help\n' "${option}" >&2
            return 1
        fi
    done
}

# macos-dmg AC-1: --dry-run exits 0, prints the build, deploy, sign and disk
# image steps, and creates neither the build directory nor the output.
test_dry_run()
{
    local fake_qt run_dir output status needle
    fake_qt=$(make_fake_qt "${work}/qt-dry-run")
    run_dir="${work}/dry-run"
    mkdir -p "${run_dir}"

    output=$(/bin/bash "${package_script}" --qt "${fake_qt}" \
        --build-dir "${run_dir}/build" --output "${run_dir}/dist" --dry-run 2>&1)
    status=$?
    if (( status != 0 )); then
        printf -- '--dry-run exited %s:\n%s\n' "${status}" "${output}" >&2
        return 1
    fi
    for needle in cmake macdeployqt codesign hdiutil; do
        if [[ ${output} != *"${needle}"* ]]; then
            printf -- '--dry-run does not print the %s step\n' "${needle}" >&2
            return 1
        fi
    done
    if [[ -e ${run_dir}/build || -e ${run_dir}/dist ]]; then
        printf -- '--dry-run created files\n' >&2
        return 1
    fi
}

# macos-sbom AC-1: the plan writes the bill of materials next to the disk image;
# --no-sbom leaves the step out.
test_sbom_step()
{
    local fake_qt output
    fake_qt=$(make_fake_qt "${work}/qt-sbom")
    output=$(/bin/bash "${package_script}" --qt "${fake_qt}" --dry-run 2>&1) || return 1
    if [[ ${output} != *"generate_sbom.py"*".spdx.json"* ]]; then
        printf 'the plan has no bill of materials:\n%s\n' "${output}" >&2
        return 1
    fi
    output=$(/bin/bash "${package_script}" --qt "${fake_qt}" --no-sbom --dry-run 2>&1) || return 1
    if [[ ${output} == *generate_sbom.py* ]]; then
        printf -- '--no-sbom still writes a bill of materials\n' >&2
        return 1
    fi
    [[ $(sbom_name "dist/TriMark-1.2.3-macos-arm64.dmg") == dist/TriMark-1.2.3-macos-arm64.spdx.json ]]
}

# macos-sbom AC-4: a Qt installation without SPDX documents stops the run before
# the build and names the folder.
test_missing_qt_sbom()
{
    local fake_qt output
    fake_qt=$(make_fake_qt "${work}/qt-no-sbom")
    if output=$(/bin/bash "${package_script}" --qt "${fake_qt}" \
        --build-dir "${work}/no-sbom/build" --output "${work}/no-sbom/dist" 2>&1); then
        printf 'the run succeeded without SPDX documents\n' >&2
        return 1
    fi
    if [[ ${output} != *"/qt-no-sbom/sbom"* || -e ${work}/no-sbom ]]; then
        printf 'unexpected result:\n%s\n' "${output}" >&2
        return 1
    fi
}

# macos-dmg AC-1: an unknown option exits non-zero with a message.
test_unknown_option()
{
    local output status
    output=$(/bin/bash "${package_script}" --not-an-option 2>&1)
    status=$?
    if (( status == 0 )); then
        printf 'an unknown option was accepted\n' >&2
        return 1
    fi
    if [[ ${output} != *"unknown option"* ]]; then
        printf 'the error does not name the unknown option:\n%s\n' "${output}" >&2
        return 1
    fi
}

# macos-dmg AC-1: a missing required tool exits non-zero and names the tool.
test_missing_tool()
{
    local fake_qt fake_bin output status tool target
    fake_qt=$(make_fake_qt "${work}/qt-missing-tool")
    fake_bin="${work}/bin-without-hdiutil"
    mkdir -p "${fake_bin}"
    for tool in uname dirname mktemp find file otool lipo cmake codesign \
                shasum stat basename cat python3; do
        target=$(command -v "${tool}")
        [[ -n ${target} ]] && ln -s "${target}" "${fake_bin}/${tool}"
    done

    output=$(PATH="${fake_bin}" /bin/bash "${package_script}" \
        --qt "${fake_qt}" --dry-run 2>&1)
    status=$?
    if (( status == 0 )); then
        printf 'the script ran without hdiutil\n' >&2
        return 1
    fi
    if [[ ${output} != *hdiutil* ]]; then
        printf 'the error does not name hdiutil:\n%s\n' "${output}" >&2
        return 1
    fi
}

# macos-dmg AC-3: ad-hoc signing is the default, and --notarize without a
# Developer ID identity is refused.
test_signing_defaults()
{
    local fake_qt output status
    fake_qt=$(make_fake_qt "${work}/qt-signing")

    output=$(/bin/bash "${package_script}" --qt "${fake_qt}" --dry-run 2>&1)
    status=$?
    if (( status != 0 )); then
        printf -- '--dry-run exited %s\n' "${status}" >&2
        return 1
    fi
    if [[ ${output} != *"codesign --force --deep --sign -"* ]]; then
        printf 'the default is not ad-hoc signing:\n%s\n' "${output}" >&2
        return 1
    fi

    output=$(/bin/bash "${package_script}" --qt "${fake_qt}" \
        --notarize some-profile 2>&1)
    status=$?
    if (( status == 0 )); then
        printf -- '--notarize was accepted with ad-hoc signing\n' >&2
        return 1
    fi
    if [[ ${output} != *"--sign"* ]]; then
        printf 'the error does not point at --sign:\n%s\n' "${output}" >&2
        return 1
    fi
}

# macos-dmg AC-2: the self-containment check rejects a bundle whose Mach-O
# file refers to a path outside the bundle and the system.
test_self_containment_rejects_external_reference()
{
    local stub app output status
    stub="${work}/stub-otool-bad"
    make_stub_tools "${stub}"
    app="${work}/bundle-bad/TriMark.app"
    mkdir -p "${app}/Contents/MacOS"
    : > "${app}/Contents/MacOS/bad-TriMark"

    output=$(PATH="${stub}:${PATH}" check_self_contained "${app}" 2>&1)
    status=$?
    if (( status == 0 )); then
        printf 'the checker accepted /opt/homebrew\n' >&2
        return 1
    fi
    if [[ ${output} != *"/opt/homebrew/lib/libfoo.dylib"* ]]; then
        printf 'the checker does not name the offending reference:\n%s\n' "${output}" >&2
        return 1
    fi
}

# macos-dmg AC-2: the self-containment check accepts a bundle that only uses
# @rpath and system libraries.
test_self_containment_accepts_bundle()
{
    local stub app
    stub="${work}/stub-otool-good"
    make_stub_tools "${stub}"
    app="${work}/bundle-good/TriMark.app"
    mkdir -p "${app}/Contents/MacOS"
    : > "${app}/Contents/MacOS/TriMark"

    if ! PATH="${stub}:${PATH}" check_self_contained "${app}" 2>&1; then
        printf 'the checker rejected a clean bundle\n' >&2
        return 1
    fi
}

# macos-dmg AC-4: the disk image is named TriMark-<version>-macos-<arch>.dmg.
test_dmg_name()
{
    local name
    name=$(dmg_name "1.2.3" "arm64")
    if [[ ${name} != "TriMark-1.2.3-macos-arm64.dmg" ]]; then
        printf 'unexpected DMG name: %s\n' "${name}" >&2
        return 1
    fi
}

# macos-dmg AC-4: dist/ is ignored by git, so a built DMG never reaches a commit.
test_dist_is_ignored()
{
    if ! ( cd "${docs_root}" && git check-ignore -q dist/TriMark-1.2.3-macos-arm64.dmg ); then
        printf 'dist/ is not ignored by git\n' >&2
        return 1
    fi
}

# macos-dmg AC-5: README explains the DMG build, arc42 records the packaging
# and ADR 0004, and the CHANGELOG names the feature.
test_documentation()
{
    local file
    for file in README.md docs/arc42.md CHANGELOG.md; do
        [[ -f ${docs_root}/${file} ]] || { printf '%s is missing\n' "${file}" >&2; return 1; }
    done
    if ! grep -q 'packaging/macos/package-macos-dmg.sh' "${docs_root}/README.md"; then
        printf 'README does not mention packaging/macos/package-macos-dmg.sh\n' >&2
        return 1
    fi
    if ! grep -q 'ADR 0004' "${docs_root}/docs/arc42.md"; then
        printf 'arc42 does not list ADR 0004\n' >&2
        return 1
    fi
    if ! grep -q 'macos-dmg' "${docs_root}/CHANGELOG.md"; then
        printf 'CHANGELOG does not name macos-dmg\n' >&2
        return 1
    fi
}

run_test test_help
run_test test_dry_run
run_test test_sbom_step
run_test test_missing_qt_sbom
run_test test_unknown_option
run_test test_missing_tool
run_test test_signing_defaults
run_test test_self_containment_rejects_external_reference
run_test test_self_containment_accepts_bundle
run_test test_dmg_name
run_test test_dist_is_ignored
run_test test_documentation

printf '\n%s test(s) failed\n' "${failures}"
(( failures == 0 ))

#!/usr/bin/env bash
# SPDX-License-Identifier: Apache-2.0
#
# @file packaging/macos/package-macos-dmg.sh
# @brief Release DMG for macOS (feature macos-dmg, ADR 0004).
#
# Builds TriMark in Release from the current checkout, makes the app bundle
# self-contained with Qt's macdeployqt, signs it (ad-hoc by default) and writes
#   <output>/TriMark-<version>-macos-<arch>.dmg, .dmg.sha256 and .spdx.json
# (software bill of materials, feature macos-sbom)
# containing TriMark.app, a link to /Applications, LICENSE and the third-party
# notices. With --sign and a Developer ID identity the nested code is signed
# with the hardened runtime; with --notarize and a notarytool keychain profile
# the DMG is notarized and stapled. Credentials never live in this repository:
# they are passed as arguments or read from the keychain.
#
#   packaging/macos/package-macos-dmg.sh                       # ad-hoc signed, dist/
#   packaging/macos/package-macos-dmg.sh --dry-run             # print the plan
#   packaging/macos/package-macos-dmg.sh --qt ~/Qt/6.12.1/macos
#
# Needs macOS with the Xcode Command Line Tools and the Qt installation used
# for the build. Relative --build-dir and --output paths are taken from the
# project root, so the default build tree and dist/ stay inside it.
set -euo pipefail

script_dir=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
readonly script_dir
project_root=$(cd "${script_dir}/../.." && pwd)
readonly project_root

qt_prefix=""
build_dir="build-release-macos"
output_dir="dist"
skip_build=0
write_sbom=1
sign_identity="-"
notarize_profile=""
dry_run=0
# Temporary folders of a real run; cleanup() removes them on every exit.
staging=""
dmg_staging=""

usage()
{
    cat <<'EOF'
Usage: packaging/macos/package-macos-dmg.sh [options]

Builds a self-contained, signed release disk image of TriMark for macOS
(ADR 0004). The result is <output>/TriMark-<version>-macos-<arch>.dmg plus a
.sha256 file and a software bill of materials (.spdx.json, SPDX 2.3).

Options:
  --qt <prefix>          Qt installation used for the build; macdeployqt is
                         taken from <prefix>/bin. Default: $QT_PREFIX, else
                         $HOME/Qt/6.12.1/macos when it exists.
  --build-dir <dir>      Build directory (default: build-release-macos).
  --output <dir>         Directory of the DMG and its checksum (default: dist).
  --skip-build           Reuse an existing build directory instead of building.
  --sign <identity>      Code signing identity; "-" (the default) signs ad-hoc.
                         A "Developer ID Application: ..." identity signs nested
                         code with the hardened runtime and a secure timestamp.
  --notarize <profile>   notarytool keychain profile; requires a Developer ID
                         with --sign. Notarizes and staples the DMG.
  --no-sbom              Write no bill of materials, for a Qt installation
                         without SPDX documents in <prefix>/sbom.
  --dry-run              Print every step without changing anything (the
                         platform and tool checks still run).
  --help                 Show this help and exit.

Relative --build-dir and --output paths are taken from the project root.

Examples:
  packaging/macos/package-macos-dmg.sh
  packaging/macos/package-macos-dmg.sh --dry-run
  packaging/macos/package-macos-dmg.sh --sign "Developer ID Application: ..." \
      --notarize trimark-notary

Tools: cmake, macdeployqt (from the Qt installation), codesign, hdiutil,
shasum, otool, file, lipo, find, mktemp, stat, basename, cat, PlistBuddy and
python3 (for the bill of materials);
notarization also needs xcrun with notarytool and stapler.
EOF
}

fail()
{
    echo "error: $*" >&2
    exit 1
}

require_command()
{
    local tool=$1
    command -v "${tool}" >/dev/null 2>&1 \
        || fail "${tool} not found on PATH; install the Xcode Command Line Tools"
}

cleanup()
{
    if [[ -n ${staging} ]]; then
        rm -rf "${staging}"
    fi
    if [[ -n ${dmg_staging} ]]; then
        rm -rf "${dmg_staging}"
    fi
}

parse_args()
{
    while [[ $# -gt 0 ]]; do
        case "$1" in
            --qt)
                [[ $# -ge 2 ]] || fail "--qt needs a value"
                qt_prefix=$2
                shift 2
                ;;
            --build-dir)
                [[ $# -ge 2 ]] || fail "--build-dir needs a value"
                build_dir=$2
                shift 2
                ;;
            --output)
                [[ $# -ge 2 ]] || fail "--output needs a value"
                output_dir=$2
                shift 2
                ;;
            --skip-build)
                skip_build=1
                shift
                ;;
            --sign)
                [[ $# -ge 2 ]] || fail "--sign needs a value"
                sign_identity=$2
                shift 2
                ;;
            --notarize)
                [[ $# -ge 2 ]] || fail "--notarize needs a keychain profile"
                notarize_profile=$2
                shift 2
                ;;
            --no-sbom)
                write_sbom=0
                shift
                ;;
            --dry-run)
                dry_run=1
                shift
                ;;
            --help | -h)
                usage
                exit 0
                ;;
            *)
                fail "unknown option $1 (see --help)"
                ;;
        esac
    done

    if [[ -n ${notarize_profile} && ${sign_identity} == - ]]; then
        fail "--notarize needs a Developer ID identity passed with --sign; ad-hoc signing cannot be notarized"
    fi
}

resolve_paths()
{
    if [[ -z ${qt_prefix} ]]; then
        if [[ -n ${QT_PREFIX:-} ]]; then
            qt_prefix=${QT_PREFIX}
        elif [[ -d ${HOME}/Qt/6.12.1/macos ]]; then
            qt_prefix=${HOME}/Qt/6.12.1/macos
        else
            fail "no Qt installation found; pass --qt <prefix> or set QT_PREFIX"
        fi
    fi
    [[ -d ${qt_prefix} ]] || fail "Qt installation not found: ${qt_prefix}"
    qt_prefix=$(cd "${qt_prefix}" && pwd)

    if [[ ${build_dir} != /* ]]; then
        build_dir="${project_root}/${build_dir}"
    fi
    if [[ ${output_dir} != /* ]]; then
        output_dir="${project_root}/${output_dir}"
    fi

    macdeployqt="${qt_prefix}/bin/macdeployqt"
    if [[ ! -x ${macdeployqt} ]]; then
        macdeployqt=$(command -v macdeployqt || true)
        [[ -n ${macdeployqt} ]] \
            || fail "macdeployqt not found at ${qt_prefix}/bin or on PATH"
    fi
    plist_buddy=/usr/libexec/PlistBuddy
    [[ -x ${plist_buddy} ]] || fail "PlistBuddy not found at ${plist_buddy}"
}

check_platform()
{
    [[ $(uname -s) == Darwin ]] \
        || fail "this script packages macOS bundles and runs only on macOS"
}

check_tools()
{
    local tool
    for tool in uname cmake codesign hdiutil shasum otool file lipo find \
                mktemp stat basename cat; do
        require_command "${tool}"
    done
    if (( write_sbom )); then
        require_command python3
    fi

    if [[ -n ${notarize_profile} ]]; then
        require_command xcrun
        xcrun --find notarytool >/dev/null 2>&1 || fail "notarytool not found"
        xcrun --find stapler >/dev/null 2>&1 || fail "stapler not found"
    fi
}

# Name of the disk image for a version and architecture (AC-4).
dmg_name()
{
    printf 'TriMark-%s-macos-%s.dmg\n' "$1" "$2"
}

# Name of the bill of materials next to a disk image (macos-sbom AC-1).
sbom_name()
{
    printf '%s.spdx.json\n' "${1%.dmg}"
}

# Qt's own bills of materials are the source of the Qt entries. Checked before
# the build, so a missing folder does not show up at the very end.
check_qt_sbom()
{
    compgen -G "${qt_prefix}/sbom/*.spdx.json" >/dev/null \
        || fail "no SPDX documents in ${qt_prefix}/sbom; use the Qt installer or pass --no-sbom"
}

# References of one Mach-O file that are neither inside the bundle
# (@rpath, @executable_path, @loader_path) nor provided by the system.
external_references()
{
    local macho=$1 line reference
    while IFS= read -r line; do
        # otool -L prints one block per architecture, each introduced by a
        # header line that ends with ':' (e.g. "path (architecture arm64):").
        [[ ${line} == *: ]] && continue
        # The reference is the first field of an indented line.
        read -r reference _ <<< "${line}"
        [[ -n ${reference} ]] || continue
        case "${reference}" in
            @rpath/* | @executable_path/* | @loader_path/* | /usr/lib/* | /System/*) ;;
            *) printf '%s\n' "${reference}" ;;
        esac
    done < <(otool -L "${macho}")
}

# Fails with the offending file and reference when a Mach-O file of the bundle
# points outside the bundle and the system (AC-2).
check_self_contained()
{
    local app=$1 macho reference bad=0
    while IFS= read -r -d '' macho; do
        case "$(file -b "${macho}")" in
            *Mach-O*) ;;
            *) continue ;;
        esac
        while IFS= read -r reference; do
            printf 'error: %s refers to %s, which is outside the bundle and the system\n' \
                "${macho#"${app}/"}" "${reference}" >&2
            bad=1
        done < <(external_references "${macho}")
    done < <(find "${app}" -type f -print0)
    return "${bad}"
}

# macdeployqt deploys Qt's position plug-ins together with QtPositioning. When
# the Qt installation lacks the optional QtSerialPort module, the copied
# libqtposition_nmea.dylib keeps a reference macdeployqt cannot resolve (it
# prints "Cannot resolve rpath @rpath/QtSerialPort..."). TriMark never uses
# geolocation, so the broken plug-in is dropped before signing instead of
# shipping a bundle with an unresolvable dependency.
remove_unavailable_plugins()
{
    local app=$1
    local plugin="${app}/Contents/PlugIns/position/libqtposition_nmea.dylib"
    if [[ -f ${plugin} && ! -d "${app}/Contents/Frameworks/QtSerialPort.framework" ]]; then
        echo "note: dropping Contents/PlugIns/position/libqtposition_nmea.dylib (needs QtSerialPort, which the bundle does not carry)"
        rm -f "${plugin}"
    fi
}

# Signs every nested bundle and dylib before the app itself, so the hardened
# runtime signature is built from the inside out (AC-3).
sign_with_identity()
{
    local app=$1 path
    while IFS= read -r -d '' path; do
        codesign --force --options runtime --timestamp \
            --sign "${sign_identity}" "${path}"
    done < <(find "${app}/Contents" -depth \
                  \( -name '*.framework' -o -name '*.app' -o -name '*.dylib' \) \
                  -print0)
    codesign --force --options runtime --timestamp \
        --sign "${sign_identity}" "${app}"
}

# Prints the commands of a real run without executing one (AC-1).
print_plan()
{
    local app="<staging>/TriMark.app"
    local dmg="${output_dir}/$(dmg_name '<version>' '<arch>')"

    printf 'dry run: no files are created\n'
    printf '\n1. build TriMark in Release from %s\n' "${project_root}"
    if (( skip_build )); then
        printf '   (skipped: --skip-build reuses %s)\n' "${build_dir}"
    else
        printf '   cmake -S %q -B %q -DCMAKE_PREFIX_PATH=%q -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF\n' \
            "${project_root}" "${build_dir}" "${qt_prefix}"
        printf '   cmake --build %q -j\n' "${build_dir}"
    fi
    printf '\n2. stage %s/src/TriMark.app in a temporary folder as %s\n' \
        "${build_dir}" "${app}"
    printf '   cp -R %q %q\n' "${build_dir}/src/TriMark.app" "${app}"
    printf '\n3. deploy the Qt runtime, plug-ins and the WebEngine helper\n'
    printf '   %q %q -always-overwrite\n' "${macdeployqt}" "${app}"
    printf '   (drop plug-ins whose Qt module is not installed, e.g. the NMEA position plug-in)\n'
    printf '\n4. check that every Mach-O file stays inside the bundle and the system\n'
    printf '   otool -L <each Mach-O file in %s>\n' "${app}"
    printf '\n5. sign\n'
    if [[ ${sign_identity} == - ]]; then
        printf '   codesign --force --deep --sign - %q\n' "${app}"
    else
        printf '   codesign --force --options runtime --timestamp --sign %q <nested code>\n' \
            "${sign_identity}"
        printf '   codesign --force --options runtime --timestamp --sign %q %q\n' \
            "${sign_identity}" "${app}"
    fi
    printf '   codesign --verify --deep --strict --verbose=2 %q\n' "${app}"
    printf '\n6. read the version and architecture and compose the DMG name\n'
    printf '   %q -c "Print :CFBundleShortVersionString" %q\n' \
        "${plist_buddy}" "${app}/Contents/Info.plist"
    printf '   lipo -archs %q\n' "${app}/Contents/MacOS/<executable>"
    printf '\n7. create the disk image\n'
    printf '   hdiutil create -volname %q -srcfolder <staging> -fs HFS+ -format UDZO -ov %q\n' \
        'TriMark <version>' "${dmg}"
    if [[ ${sign_identity} != - ]]; then
        printf '   codesign --sign %q --timestamp %q\n' "${sign_identity}" "${dmg}"
    fi
    printf '   hdiutil verify %q\n' "${dmg}"
    if [[ -n ${notarize_profile} ]]; then
        printf '\n8. notarize and staple\n'
        printf '   xcrun notarytool submit %q --keychain-profile %q --wait\n' \
            "${dmg}" "${notarize_profile}"
        printf '   xcrun stapler staple %q\n' "${dmg}"
    fi
    printf '\n9. write the checksum next to the disk image\n'
    printf '   shasum -a 256 %q > %q\n' "$(basename "${dmg}")" "$(basename "${dmg}").sha256"
    if (( write_sbom )); then
        printf '\n10. write the bill of materials next to the disk image\n'
        printf '   python3 packaging/sbom/generate_sbom.py --app %q --artifact %q --qt %q --notices resources/licenses/THIRD_PARTY_NOTICES.md --output %q\n' \
            "${app}" "${dmg}" "${qt_prefix}" "$(sbom_name "${dmg}")"
    fi
    printf '\nThe DMG contains TriMark.app, a link to /Applications, LICENSE and THIRD_PARTY_NOTICES.md.\n'
}

main()
{
    parse_args "$@"
    check_platform
    resolve_paths
    check_tools

    if (( dry_run )); then
        print_plan
        return 0
    fi

    if (( write_sbom )); then
        check_qt_sbom
    fi

    if (( ! skip_build )); then
        echo "==> configuring and building TriMark in Release"
        cmake -S "${project_root}" -B "${build_dir}" \
            -DCMAKE_PREFIX_PATH="${qt_prefix}" \
            -DCMAKE_BUILD_TYPE=Release \
            -DBUILD_TESTING=OFF
        cmake --build "${build_dir}" -j
    fi

    local built_app="${build_dir}/src/TriMark.app"
    [[ -d ${built_app} ]] \
        || fail "no app bundle at ${built_app}; build it first or drop --skip-build"

    local app temp_root
    temp_root=${TMPDIR:-/tmp}
    temp_root=${temp_root%/}
    staging=$(mktemp -d "${temp_root}/trimark-dmg-stage.XXXXXX")
    dmg_staging=$(mktemp -d "${temp_root}/trimark-dmg-volume.XXXXXX")
    trap cleanup EXIT
    app="${staging}/TriMark.app"

    echo "==> staging the release bundle"
    cp -R "${built_app}" "${app}"

    echo "==> deploying the Qt runtime with macdeployqt"
    "${macdeployqt}" "${app}" -always-overwrite

    remove_unavailable_plugins "${app}"

    echo "==> checking that the bundle is self-contained"
    check_self_contained "${app}" \
        || fail "the bundle refers to paths outside itself and the system (see above)"

    echo "==> signing (${sign_identity})"
    if [[ ${sign_identity} == - ]]; then
        codesign --force --deep --sign - "${app}"
    else
        sign_with_identity "${app}"
    fi
    codesign --verify --deep --strict --verbose=2 "${app}"

    local version executable archs arch
    version=$("${plist_buddy}" -c 'Print :CFBundleShortVersionString' \
        "${app}/Contents/Info.plist")
    executable=$("${plist_buddy}" -c 'Print :CFBundleExecutable' \
        "${app}/Contents/Info.plist")
    archs=$(lipo -archs "${app}/Contents/MacOS/${executable}")
    if [[ ${archs} == *" "* ]]; then
        arch=universal
    else
        arch=${archs}
    fi

    local dmg="${output_dir}/$(dmg_name "${version}" "${arch}")"
    mkdir -p "${output_dir}"
    # An older file would not belong to the new disk image.
    rm -f "$(sbom_name "${dmg}")"

    echo "==> creating ${dmg}"
    cp -R "${app}" "${dmg_staging}/TriMark.app"
    ln -s /Applications "${dmg_staging}/Applications"
    cp "${project_root}/LICENSE" "${project_root}/resources/licenses/THIRD_PARTY_NOTICES.md" \
        "${dmg_staging}/"
    hdiutil create -volname "TriMark ${version}" -srcfolder "${dmg_staging}" \
        -fs HFS+ -format UDZO -ov "${dmg}"
    if [[ ${sign_identity} != - ]]; then
        codesign --sign "${sign_identity}" --timestamp "${dmg}"
    fi
    hdiutil verify "${dmg}"

    if [[ -n ${notarize_profile} ]]; then
        echo "==> notarizing with the keychain profile ${notarize_profile}"
        xcrun notarytool submit "${dmg}" --keychain-profile "${notarize_profile}" --wait
        xcrun stapler staple "${dmg}"
    fi

    echo "==> writing the checksum"
    ( cd "${output_dir}" && shasum -a 256 "$(basename "${dmg}")" \
        > "$(basename "${dmg}").sha256" )

    if (( write_sbom )); then
        # Last, because it contains the hash of the finished disk image.
        echo "==> writing the bill of materials"
        python3 "${project_root}/packaging/sbom/generate_sbom.py" \
            --app "${app}" --artifact "${dmg}" --qt "${qt_prefix}" \
            --notices "${project_root}/resources/licenses/THIRD_PARTY_NOTICES.md" \
            --output "$(sbom_name "${dmg}")"
    fi

    printf '\ncreated %s\n' "${dmg}"
    printf 'size: %s bytes\n' "$(stat -f '%z' "${dmg}")"
    printf 'sha256: %s\n' "$(cat "${dmg}.sha256")"
}

if [[ ${BASH_SOURCE[0]} == "$0" ]]; then
    main "$@"
fi


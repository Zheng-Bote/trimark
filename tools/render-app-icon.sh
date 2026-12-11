#!/usr/bin/env bash
# SPDX-License-Identifier: Apache-2.0
#
# TriMark application icon generator (feature app-icon).
#
# Renders every derived icon file from resources/app-icon/trimark.svg:
#   trimark-{16,32,48,64,128,256,512}.png  window icon sizes (committed)
#   trimark.ico                            Windows executable icon (committed)
#   trimark.icns                           macOS bundle icon (committed)
#
# The derived files are committed, so a normal build needs none of these tools.
# Run this script only after changing the master:
#   tools/render-app-icon.sh
#
# Needs rsvg-convert and ImageMagick (magick); the .icns additionally needs
# macOS's iconutil. Elsewhere the script keeps the committed .icns and says so.
# Running it twice produces byte-identical files.
set -euo pipefail

script_dir=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
readonly script_dir
project_root=$(cd "${script_dir}/.." && pwd)
readonly project_root
readonly icon_dir="${project_root}/resources/app-icon"
readonly master="${icon_dir}/trimark.svg"

readonly png_sizes=(16 32 48 64 128 256 512)
# The .ico carries the sizes Windows asks for; 24 px is not committed as a PNG.
readonly ico_sizes=(16 24 32 48 64 128 256)

fail()
{
    echo "error: $*" >&2
    exit 1
}

require_command()
{
    command -v "$1" >/dev/null 2>&1 \
        || fail "$1 not found; install it to regenerate the app icon"
}

require_command rsvg-convert
require_command magick
[[ -f "${master}" ]] || fail "master icon ${master} is missing"

readonly is_macos=$([[ $(uname -s) == Darwin ]] && echo yes || echo no)
if [[ ${is_macos} == yes ]]; then
    require_command iconutil
fi

work_dir=$(mktemp -d "${TMPDIR:-/tmp}/trimark-app-icon.XXXXXX")
readonly work_dir
trap 'rm -rf "${work_dir}"' EXIT

render_png()
{
    local size=$1
    rsvg-convert --width "${size}" --height "${size}" \
        --output "${work_dir}/trimark-${size}.png" "${master}"
}

# The committed PNGs, the ICO sizes and the 1024 px icon that only the .icns
# needs (icon_512x512@2x.png).
for size in "${png_sizes[@]}" "${ico_sizes[@]}" 1024; do
    render_png "${size}"
done

for size in "${png_sizes[@]}"; do
    cp "${work_dir}/trimark-${size}.png" "${icon_dir}/trimark-${size}.png"
done

ico_inputs=()
for size in "${ico_sizes[@]}"; do
    ico_inputs+=("${work_dir}/trimark-${size}.png")
done
magick "${ico_inputs[@]}" "${icon_dir}/trimark.ico"

# iconutil expects the fixed icon_<size>x<size>[@2x] names inside an .iconset.
build_iconset()
{
    local iconset=$1
    mkdir -p "${iconset}"
    cp "${work_dir}/trimark-16.png" "${iconset}/icon_16x16.png"
    cp "${work_dir}/trimark-32.png" "${iconset}/icon_16x16@2x.png"
    cp "${work_dir}/trimark-32.png" "${iconset}/icon_32x32.png"
    cp "${work_dir}/trimark-64.png" "${iconset}/icon_32x32@2x.png"
    cp "${work_dir}/trimark-128.png" "${iconset}/icon_128x128.png"
    cp "${work_dir}/trimark-256.png" "${iconset}/icon_128x128@2x.png"
    cp "${work_dir}/trimark-256.png" "${iconset}/icon_256x256.png"
    cp "${work_dir}/trimark-512.png" "${iconset}/icon_256x256@2x.png"
    cp "${work_dir}/trimark-512.png" "${iconset}/icon_512x512.png"
    cp "${work_dir}/trimark-1024.png" "${iconset}/icon_512x512@2x.png"
}

if [[ ${is_macos} == yes ]]; then
    build_iconset "${work_dir}/trimark.iconset"
    iconutil --convert icns --output "${icon_dir}/trimark.icns" \
        "${work_dir}/trimark.iconset"
else
    echo "note: not macOS, keeping the committed trimark.icns"
fi

echo "rendered the app icon into ${icon_dir}"

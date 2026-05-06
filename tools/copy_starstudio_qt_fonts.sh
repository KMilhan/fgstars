#!/usr/bin/env bash
set -euo pipefail

repo_root=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
cd "$repo_root"

source_dir=${1:-third_party/adwaita-fonts}
destination_dir=${2:-zig-out/lib/fonts}

required_fonts=(
    sans/AdwaitaSans-Regular.ttf
    sans/AdwaitaSans-Italic.ttf
    mono/AdwaitaMono-Regular.ttf
    mono/AdwaitaMono-Bold.ttf
    mono/AdwaitaMono-Italic.ttf
    mono/AdwaitaMono-BoldItalic.ttf
)

printf 'qt_font_bundle=starstudio\n'
printf 'qt_font_source=%s\n' "$source_dir"
printf 'qt_font_destination=%s\n' "$destination_dir"

if [[ ! -f "${source_dir}/LICENSE" ]]; then
    printf 'missing_qt_font_license=%s\n' "${source_dir}/LICENSE" >&2
    exit 1
fi

rm -rf "$destination_dir"
mkdir -p "$destination_dir"

for font in "${required_fonts[@]}"; do
    source_font="${source_dir}/${font}"
    if [[ ! -f "$source_font" ]]; then
        printf 'missing_qt_font=%s\n' "$source_font" >&2
        exit 1
    fi

    install -m 0644 "$source_font" "${destination_dir}/$(basename "$font")"
    printf 'qt_font_file=%s\n' "${destination_dir}/$(basename "$font")"
done

install -m 0644 "${source_dir}/LICENSE" "${destination_dir}/LICENSE.adwaita-fonts"
printf 'qt_font_license=%s\n' "${destination_dir}/LICENSE.adwaita-fonts"
printf 'qt_font_bundle_status=pass\n'

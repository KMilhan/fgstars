#!/usr/bin/env bash
set -euo pipefail

REPO_ROOT=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
cd "$REPO_ROOT"

source_root=${1:-.zig-cache/qt-src}

qt_archives=(
    "qtbase 231ad85979864d914dc9568a1b71c91d6cf20d7b2021d059103bf0eb51cb755e"
    "qtsvg dfa8d653be07087d9407ed4a4ebae847f8953e0b7abd829f089803ab652a30e6"
    "qttools cfb1993d7a10848965b01b9cf33a54b8a4ba4e5e3a6d28d59483e73f10d9fc76"
    "qtwayland e710e6e760f92922b86e4dd68f6bbe94ef6510919519d1b0068e874b5ad84d37"
)

printf 'qt_source_tree=starstudio\n'
printf 'source_root=%s\n' "$source_root"

mkdir -p "$source_root"

for archive_record in "${qt_archives[@]}"; do
    read -r name checksum <<<"$archive_record"
    archive="third_party/qt/sources/${name}-everywhere-src-6.11.0.tar.xz"
    destination="${source_root}/${name}"

    if [[ ! -f "$archive" ]]; then
        printf 'missing_qt_archive=%s\n' "$archive" >&2
        exit 1
    fi

    actual_checksum=$(sha256sum "$archive" | awk '{print $1}')
    if [[ "$actual_checksum" != "$checksum" ]]; then
        printf 'bad_qt_archive_checksum=%s expected=%s actual=%s\n' "$archive" "$checksum" "$actual_checksum" >&2
        exit 1
    fi

    rm -rf "$destination"
    mkdir -p "$destination"
    tar -xJf "$archive" -C "$destination" --strip-components=1

    patch_dir="third_party/patches/${name}"
    if [[ -d "$patch_dir" ]]; then
        while IFS= read -r patch_file; do
            patch -d "$destination" -p1 < "$patch_file"
            printf 'qt_source_tree_patch=%s\n' "$patch_file"
        done < <(find "$patch_dir" -maxdepth 1 -type f -name '*.patch' | sort)
    fi

    if [[ ! -d "${destination}/LICENSES" ]]; then
        printf 'missing_qt_licenses_dir=%s\n' "${destination}/LICENSES" >&2
        exit 1
    fi

    printf 'qt_source_tree_module=%s\n' "$destination"
done

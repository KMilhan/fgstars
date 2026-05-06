#!/usr/bin/env bash
set -euo pipefail

REPO_ROOT=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
cd "$REPO_ROOT"

source_root=${1:-.zig-cache/qt-src}
lock_file="${source_root}.lock"

qt_archives=(
    "qtbase 231ad85979864d914dc9568a1b71c91d6cf20d7b2021d059103bf0eb51cb755e"
    "qtsvg dfa8d653be07087d9407ed4a4ebae847f8953e0b7abd829f089803ab652a30e6"
    "qttools cfb1993d7a10848965b01b9cf33a54b8a4ba4e5e3a6d28d59483e73f10d9fc76"
    "qtwayland e710e6e760f92922b86e4dd68f6bbe94ef6510919519d1b0068e874b5ad84d37"
)

printf 'qt_source_tree=starstudio\n'
printf 'source_root=%s\n' "$source_root"

mkdir -p "$source_root"
exec 9>"$lock_file"
flock 9
printf 'qt_source_tree_lock=%s\n' "$lock_file"

for archive_record in "${qt_archives[@]}"; do
    read -r name checksum <<<"$archive_record"
    archive="third_party/qt/sources/${name}-everywhere-src-6.11.0.tar.xz"
    destination="${source_root}/${name}"
    stamp="${destination}/.starstudio-source.signature"

    if [[ ! -f "$archive" ]]; then
        printf 'missing_qt_archive=%s\n' "$archive" >&2
        exit 1
    fi

    actual_checksum=$(sha256sum "$archive" | awk '{print $1}')
    if [[ "$actual_checksum" != "$checksum" ]]; then
        printf 'bad_qt_archive_checksum=%s expected=%s actual=%s\n' "$archive" "$checksum" "$actual_checksum" >&2
        exit 1
    fi

    patch_dir="third_party/patches/${name}"
    patch_files=()
    if [[ -d "$patch_dir" ]]; then
        mapfile -t patch_files < <(find "$patch_dir" -maxdepth 1 -type f -name '*.patch' | sort)
    fi
    patch_signature=$(if [[ "${#patch_files[@]}" -gt 0 ]]; then sha256sum "${patch_files[@]}"; fi)
    expected_signature=$(printf '%s\n%s\n' "$checksum" "$patch_signature" | sha256sum | awk '{print $1}')

    if [[ -d "${destination}/LICENSES" && -f "$stamp" && "$(cat "$stamp")" == "$expected_signature" ]]; then
        printf 'qt_source_tree_module=%s\n' "$destination"
        continue
    fi

    temp_destination="${destination}.tmp.$$"
    rm -rf "$temp_destination"
    mkdir -p "$temp_destination"
    tar -xJf "$archive" -C "$temp_destination" --strip-components=1

    for patch_file in "${patch_files[@]}"; do
        patch -d "$temp_destination" -p1 < "$patch_file"
        printf 'qt_source_tree_patch=%s\n' "$patch_file"
    done

    if [[ ! -d "${temp_destination}/LICENSES" ]]; then
        printf 'missing_qt_licenses_dir=%s\n' "${temp_destination}/LICENSES" >&2
        exit 1
    fi

    printf '%s\n' "$expected_signature" > "${temp_destination}/.starstudio-source.signature"
    rm -rf "$destination"
    mv "$temp_destination" "$destination"

    printf 'qt_source_tree_module=%s\n' "$destination"
done

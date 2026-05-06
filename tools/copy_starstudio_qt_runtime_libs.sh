#!/usr/bin/env bash
set -euo pipefail

source_dir=${1:-.zig-cache/qt-prefix/lib}
destination=${2:-zig-out/lib}

printf 'qt_runtime_lib_bundle=starstudio\n'
printf 'source_root=%s\n' "$source_dir"
printf 'destination=%s\n' "$destination"

if [[ ! -d "$source_dir" ]]; then
    printf 'missing_qt_runtime_lib_source=%s\n' "$source_dir" >&2
    exit 1
fi

mkdir -p "$destination"

shopt -s nullglob
qt_libraries=("$source_dir"/libQt6*.so*)
shopt -u nullglob

if [[ "${#qt_libraries[@]}" -eq 0 ]]; then
    printf 'missing_qt_runtime_libraries=%s\n' "$source_dir" >&2
    exit 1
fi

for qt_library in "${qt_libraries[@]}"; do
    cp -a "$qt_library" "$destination/"
done

mapfile -t copied_libraries < <(find "$destination" -maxdepth 1 -type f -o -type l | awk -F/ '/libQt6.*\.so/ {print $NF}' | sort -u)
for copied_library in "${copied_libraries[@]}"; do
    printf 'copied_qt_runtime_lib=%s/%s\n' "$destination" "$copied_library"
done

for required_library in libQt6Core.so.6 libQt6Gui.so.6 libQt6Widgets.so.6 libQt6DBus.so.6; do
    if [[ -e "$destination/$required_library" ]]; then
        printf 'required_qt_runtime_lib=%s:present\n' "$required_library"
    else
        printf 'required_qt_runtime_lib=%s:missing\n' "$required_library" >&2
        exit 1
    fi
done

printf 'qt_runtime_lib_bundle_status=pass\n'

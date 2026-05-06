#!/usr/bin/env bash
set -euo pipefail

REPO_ROOT=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
cd "$REPO_ROOT"

binary=${1:-zig-out/native/bin/starstudio}
prefix=${2:-.zig-cache/qt-prefix}
absolute_prefix=$(realpath -m "$prefix")

printf 'zig_native_product=starstudio\n'
printf 'binary=%s\n' "$binary"
printf 'qt_prefix_dir=%s\n' "$absolute_prefix"

if [[ ! -x "$binary" ]]; then
    printf 'missing_zig_native_product_binary=%s\n' "$binary" >&2
    exit 1
fi

mapfile -t qt_libraries < <(ldd "$binary" | awk '/libQt6/ {print $1 " " $3}' | sort -u)
if [[ "${#qt_libraries[@]}" -eq 0 ]]; then
    printf 'missing_zig_native_product_qt_libraries=%s\n' "$binary" >&2
    exit 1
fi

for qt_library in "${qt_libraries[@]}"; do
    printf 'zig_native_product_qt_library=%s\n' "$qt_library"
    if [[ "$qt_library" == *" /usr/"* ]]; then
        printf 'host_qt_zig_native_product_library=%s\n' "$qt_library" >&2
        exit 1
    fi
    if [[ "$qt_library" != *" ${absolute_prefix}/"* ]]; then
        printf 'unexpected_zig_native_product_qt_library=%s\n' "$qt_library" >&2
        exit 1
    fi
done

mapfile -t kde_libraries < <(ldd "$binary" | awk '/libKF6/ {print $1 " " $3}' | sort -u)
if [[ "${#kde_libraries[@]}" -gt 0 ]]; then
    for kde_library in "${kde_libraries[@]}"; do
        printf 'forbidden_zig_native_product_kde_library=%s\n' "$kde_library" >&2
    done
    exit 1
fi

printf 'zig_native_product_status=pass\n'

#!/usr/bin/env bash
set -euo pipefail

REPO_ROOT=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
cd "$REPO_ROOT"

binary=${1:-zig-out/bin/starstudio}
prefix=${2:-zig-out/lib}
absolute_prefix=$(realpath -m "$prefix")

printf 'zig_native_product=starstudio\n'
printf 'binary=%s\n' "$binary"
printf 'qt_prefix_dir=%s\n' "$absolute_prefix"

if [[ ! -x "$binary" ]]; then
    printf 'missing_zig_native_product_binary=%s\n' "$binary" >&2
    exit 1
fi

qt_conf="$(dirname "$binary")/qt.conf"
if [[ -f "$qt_conf" ]]; then
    printf 'portable_qt_conf=%s\n' "$qt_conf"
else
    printf 'missing_portable_qt_conf=%s\n' "$qt_conf" >&2
    exit 1
fi

if rg -q '^Fonts = ../lib/fonts$' "$qt_conf"; then
    printf 'portable_qt_font_path=../lib/fonts\n'
else
    printf 'missing_portable_qt_font_path=%s\n' "$qt_conf" >&2
    exit 1
fi

font_dir="$(dirname "$binary")/../lib/fonts"
for font in AdwaitaSans-Regular.ttf AdwaitaMono-Regular.ttf; do
    if [[ -f "${font_dir}/${font}" ]]; then
        printf 'portable_qt_font=%s\n' "${font_dir}/${font}"
    else
        printf 'missing_portable_qt_font=%s\n' "${font_dir}/${font}" >&2
        exit 1
    fi
done

runpath=$(readelf -d "$binary" | awk '/RPATH|RUNPATH/ {print $0}' || true)
printf 'zig_native_product_runpath=%s\n' "$runpath"
if [[ "$runpath" == *".zig-cache"* || "$runpath" == *"/usr/lib"* ]]; then
    printf 'nonportable_zig_native_product_runpath=%s\n' "$runpath" >&2
    exit 1
fi

mapfile -t qt_libraries < <(ldd "$binary" | awk '/libQt6/ {print $1 " " $3}' | sort -u)
if [[ "${#qt_libraries[@]}" -eq 0 ]]; then
    printf 'missing_zig_native_product_qt_libraries=%s\n' "$binary" >&2
    exit 1
fi

for qt_library in "${qt_libraries[@]}"; do
    qt_library_name=${qt_library%% *}
    qt_library_path=${qt_library#* }
    canonical_qt_library_path=$(realpath -m "$qt_library_path")
    printf 'zig_native_product_qt_library=%s %s\n' "$qt_library_name" "$canonical_qt_library_path"
    if [[ "$canonical_qt_library_path" == /usr/* ]]; then
        printf 'host_qt_zig_native_product_library=%s %s\n' "$qt_library_name" "$canonical_qt_library_path" >&2
        exit 1
    fi
    if [[ "$canonical_qt_library_path" != "$absolute_prefix/"* ]]; then
        printf 'unexpected_zig_native_product_qt_library=%s %s\n' "$qt_library_name" "$canonical_qt_library_path" >&2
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

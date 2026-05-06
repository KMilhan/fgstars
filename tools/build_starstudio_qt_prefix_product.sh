#!/usr/bin/env bash
set -euo pipefail

REPO_ROOT=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
cd "$REPO_ROOT"

prefix=${1:-.zig-cache/qt-prefix}
build_dir=${2:-.zig-cache/starstudio-product}
destination=${3:-zig-out/bin/starstudio}
absolute_prefix=$(realpath -m "$prefix")
binary="${build_dir}/bin/starstudio"

if [[ ! -f "${absolute_prefix}/lib/cmake/Qt6/Qt6Config.cmake" ]]; then
    printf 'missing_qt_prefix_config=%s\n' "${absolute_prefix}/lib/cmake/Qt6/Qt6Config.cmake" >&2
    exit 1
fi

printf 'starstudio_qt_prefix_product=starstudio\n'
printf 'qt_prefix_dir=%s\n' "$absolute_prefix"
printf 'product_build_dir=%s\n' "$build_dir"
printf 'product_destination=%s\n' "$destination"

cmake -S tools/starstudio-product -B "$build_dir" -GNinja \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_PREFIX_PATH="$absolute_prefix" \
    -DQt6_DIR="${absolute_prefix}/lib/cmake/Qt6" \
    -DSTARSTUDIO_REPO_ROOT="$REPO_ROOT" \
    -DCMAKE_BUILD_RPATH="${absolute_prefix}/lib" \
    -DCMAKE_INSTALL_RPATH="${absolute_prefix}/lib"

cmake --build "$build_dir" --target starstudio --parallel "$(nproc)"

if [[ ! -x "$binary" ]]; then
    printf 'missing_qt_prefix_product_binary=%s\n' "$binary" >&2
    exit 1
fi

mapfile -t qt_libraries < <(ldd "$binary" | awk '/libQt6/ {print $1 " " $3}' | sort -u)
if [[ "${#qt_libraries[@]}" -eq 0 ]]; then
    printf 'missing_qt_prefix_product_libraries=%s\n' "$binary" >&2
    exit 1
fi

for qt_library in "${qt_libraries[@]}"; do
    printf 'qt_prefix_product_library=%s\n' "$qt_library"
    if [[ "$qt_library" == *" /usr/"* ]]; then
        printf 'host_qt_prefix_product_library=%s\n' "$qt_library" >&2
        exit 1
    fi
    if [[ "$qt_library" != *" ${absolute_prefix}/"* ]]; then
        printf 'unexpected_qt_prefix_product_library=%s\n' "$qt_library" >&2
        exit 1
    fi
done

mapfile -t kde_libraries < <(ldd "$binary" | awk '/libKF6/ {print $1 " " $3}' | sort -u)
if [[ "${#kde_libraries[@]}" -gt 0 ]]; then
    for kde_library in "${kde_libraries[@]}"; do
        printf 'forbidden_qt_prefix_product_kde_library=%s\n' "$kde_library" >&2
    done
    exit 1
fi

mkdir -p "$(dirname "$destination")"
cp -a "$binary" "$destination"
printf 'qt_prefix_product_copied=%s\n' "$destination"
printf 'qt_prefix_product_status=pass\n'

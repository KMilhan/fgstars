#!/usr/bin/env bash
set -euo pipefail

REPO_ROOT=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
cd "$REPO_ROOT"

prefix=${1:-.zig-cache/qt-prefix}
build_dir=${2:-.zig-cache/starstudio-qt-prefix-smoke}
absolute_prefix=$(realpath -m "$prefix")
binary="${build_dir}/starstudio_qt_prefix_smoke"

if [[ ! -f "${absolute_prefix}/lib/cmake/Qt6/Qt6Config.cmake" ]]; then
    printf 'missing_qt_prefix_config=%s\n' "${absolute_prefix}/lib/cmake/Qt6/Qt6Config.cmake" >&2
    exit 1
fi

printf 'qt_prefix_smoke=starstudio\n'
printf 'qt_prefix_dir=%s\n' "$absolute_prefix"
printf 'smoke_build_dir=%s\n' "$build_dir"

cmake -S tools/qt-prefix-smoke -B "$build_dir" -GNinja \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_PREFIX_PATH="$absolute_prefix" \
    -DQt6_DIR="${absolute_prefix}/lib/cmake/Qt6" \
    -DSTARSTUDIO_REPO_ROOT="$REPO_ROOT" \
    -DCMAKE_INSTALL_RPATH="${absolute_prefix}/lib"

cmake --build "$build_dir" --parallel "$(nproc)"

mapfile -t qt_libraries < <(ldd "$binary" | awk '/libQt6/ {print $1 " " $3}' | sort -u)
if [[ "${#qt_libraries[@]}" -eq 0 ]]; then
    printf 'missing_qt_prefix_smoke_libraries=%s\n' "$binary" >&2
    exit 1
fi

for qt_library in "${qt_libraries[@]}"; do
    printf 'qt_prefix_smoke_library=%s\n' "$qt_library"
    if [[ "$qt_library" == *" /usr/"* ]]; then
        printf 'host_qt_prefix_smoke_library=%s\n' "$qt_library" >&2
        exit 1
    fi
    if [[ "$qt_library" != *" ${absolute_prefix}/"* ]]; then
        printf 'unexpected_qt_prefix_smoke_library=%s\n' "$qt_library" >&2
        exit 1
    fi
done

QT_QPA_PLATFORM=offscreen \
QT_PLUGIN_PATH="${absolute_prefix}/plugins" \
LD_LIBRARY_PATH="${absolute_prefix}/lib${LD_LIBRARY_PATH:+:${LD_LIBRARY_PATH}}" \
    "$binary"

printf 'qt_prefix_smoke_status=pass\n'

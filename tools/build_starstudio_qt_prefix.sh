#!/usr/bin/env bash
set -euo pipefail

REPO_ROOT=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
cd "$REPO_ROOT"

build_root=${1:-.zig-cache/qt-build}
prefix=${2:-.zig-cache/qt-prefix}
source_root=${3:-.zig-cache/qt-src}

qtbase_source="${source_root}/qtbase"
qtbase_build="${build_root}/qtbase"
absolute_prefix=$(realpath -m "$prefix")

if [[ ! -x "${qtbase_source}/configure" ]]; then
    printf 'missing_qtbase_configure=%s\n' "${qtbase_source}/configure" >&2
    exit 1
fi

printf 'qt_prefix=starstudio\n'
printf 'qtbase_source=%s\n' "$qtbase_source"
printf 'qtbase_build=%s\n' "$qtbase_build"
printf 'qt_prefix_dir=%s\n' "$absolute_prefix"

mkdir -p "$qtbase_build"

if [[ ! -f "${qtbase_build}/CMakeCache.txt" ]]; then
    (
        cd "$qtbase_build"
        "${REPO_ROOT}/${qtbase_source}/configure" \
            -prefix "$absolute_prefix" \
            -release \
            -shared \
            -opensource \
            -confirm-license \
            -nomake examples \
            -nomake tests \
            -warnings-are-errors \
            -ccache \
            -- \
            -DQT_BUILD_EXAMPLES=OFF \
            -DQT_BUILD_TESTS=OFF
    )
fi

cmake --build "$qtbase_build" --parallel "$(nproc)"
cmake --install "$qtbase_build"

required_outputs=(
    "${absolute_prefix}/lib/cmake/Qt6/Qt6Config.cmake"
    "${absolute_prefix}/lib/libQt6Core.so"
    "${absolute_prefix}/lib/libQt6Gui.so"
    "${absolute_prefix}/lib/libQt6Widgets.so"
    "${absolute_prefix}/plugins/platforms/libqxcb.so"
    "${absolute_prefix}/plugins/sqldrivers/libqsqlite.so"
)

for required_output in "${required_outputs[@]}"; do
    if [[ ! -e "$required_output" ]]; then
        printf 'missing_qt_prefix_output=%s\n' "$required_output" >&2
        exit 1
    fi
    printf 'qt_prefix_output=%s\n' "$required_output"
done
